#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <thread>
#include <vector>
#include "bots/net.hpp"
#include "core/uttt.hpp"

struct NodeNet {
    static constexpr uint8_t LEAF = 0, EXPANDING = 1, READY = 2;

    int parent = -1;
    int first_child = -1;
    std::atomic<uint64_t> stats = 0;
    uint8_t child_count = 0;
    uint8_t move = 0;
    std::atomic<int8_t> proven = 0;
    std::atomic<uint8_t> state = LEAF;
    float share = 0;

    static constexpr int SCALE = 512;
    static constexpr int SCORE_BITS = 37;
    static constexpr uint64_t MIDDLE = 1ULL << (SCORE_BITS - 1);

    static int visits_of(uint64_t s) { return int(s >> SCORE_BITS); }
    static double score_of(uint64_t s) {
        return double(int64_t(s & (2 * MIDDLE - 1)) - int64_t(MIDDLE)) / SCALE;
    }
    static uint64_t pack(int visits, int score) { return (uint64_t(visits) << SCORE_BITS) + uint64_t(int64_t(score)); }

    int visits() const { return visits_of(load()); }
    double score() const { return score_of(load()); }
    uint64_t load() const { return stats.load(std::memory_order_relaxed) + MIDDLE; }
    uint64_t add(int visits, int score) {
        return stats.fetch_add(pack(visits, score), std::memory_order_relaxed) + MIDDLE;
    }

    void copy_from(const NodeNet &other) {
        parent = other.parent;
        first_child = other.first_child;
        stats = other.stats.load();
        child_count = other.child_count;
        move = other.move;
        proven = other.proven.load();
        state = other.state.load();
        share = other.share;
    }
};

struct MctsNet {
    static constexpr int EXPAND_AFTER = 1;

    const Net* net;
    std::vector<NodeNet> nodes;
    std::atomic<int> used = 0;
    int root = 0;
    Base base;
    int thread_looks_value = 250; //may change on different cpus, its the rate of which another thread should be spawned since overhead when making new threads


    std::atomic<bool> full = false;
    Board last_board;
    double curiosity = 0.6;
    double move_curiosity = 0.5;
    double pessimism = 0.1;
    int threads;
    bool grows = false;
    std::atomic<bool> stop = false;

    MctsNet(const Net& net, int threads, size_t max_bytes = 800'000'000) : net(&net), nodes(max_bytes / sizeof(NodeNet)), threads(threads) {}

    void reset() {
        NodeNet root;
        nodes[0].copy_from(root);
        this->root = 0;
        used = 1;
        full = false;
    }

    void expand(int node, Board &board) {
        uint8_t expected = NodeNet::LEAF;
        if (full || !nodes[node].state.compare_exchange_strong(expected, NodeNet::EXPANDING)) return;

        Moves moves = board.legal_moves();
        int first = used.fetch_add(moves.count);

        if (first + moves.count > (int)nodes.size()) {
            used.fetch_sub(moves.count);
            full = true;
            nodes[node].state = NodeNet::LEAF;
            return;
        }

        float shares[81];
        if (net -> has_moves) suggest(*net, board, moves, shares, &base);

        for (int i = 0; i < moves.count; i++) {
            NodeNet child;
            child.parent = node;
            child.move = moves.list[i];
            if (net->has_moves) child.share = shares[i];
            nodes[first + i].copy_from(child);
        }

        nodes[node].first_child = first;
        nodes[node].child_count = moves.count;
        nodes[node].state = NodeNet::READY;
    }

    static constexpr int TABLE = 4096;
    static inline const std::vector<float> one_over = [] {
        std::vector<float> table(TABLE + 1, 0.0f);
        for (int n = 1; n <= TABLE; n++) {
            table[n] = 1.0f / n;
        }
        return table;
    }();
    static float inverse(int n) { return n <= TABLE ? one_over[n] : 1.0f / n; }

    int pick_suggested(int node) {
        uint64_t stats = nodes[node].load();
        int visits = std::max(1, NodeNet::visits_of(stats));
        float average = float(-NodeNet::score_of(stats)) * inverse(visits);
        float bonus = float(move_curiosity) * std::sqrt(float(visits));
        float unvisited = average - float(pessimism);

        int best = -1;
        float best_value = -1e9f;
        int first = nodes[node].first_child;
        for (int i = 0; i < nodes[node].child_count; i++) {
            NodeNet &child = nodes[first + i];
            if (child.proven == -1) continue;

            uint64_t child_stats = child.load();
            int child_visits = NodeNet::visits_of(child_stats);
            float score = child_visits ? float(NodeNet::score_of(child_stats)) * inverse(child_visits) : unvisited;

            float value = score + bonus * child.share * inverse(1 + child_visits);
            if (value > best_value) {
                best_value = value;
                best = first + i;
            }
        }
        return best;
    }

    int pick_child(int node) {
        if (net->has_moves) return pick_suggested(node);

        int best = -1;
        double best_value = -1e9;
        double log_visits = std::log(std::max(1, nodes[node].visits()));

        for (int i = 0; i < nodes[node].child_count; i++) {
            int index = nodes[node].first_child + i;
            NodeNet &child = nodes[index];
            if (child.proven == -1) continue;

            uint64_t stats = child.load();
            int visits = NodeNet::visits_of(stats);
            if (visits == 0) return index;

            double value = NodeNet::score_of(stats) / visits + curiosity * std::sqrt(log_visits / visits);
            if (value > best_value) {
                best_value = value;
                best = index;
            }
        }
        return best;
    }

    void update_proven(int node) {
        bool all_lost = true;
        for (int i = 0; i < nodes[node].child_count; i++) {
            int p = nodes[nodes[node].first_child + i].proven;
            if (p == 1) {
                nodes[node].proven = -1;
                return;
            }
            if (p != -1) all_lost = false;
        }
        if (all_lost) nodes[node].proven = 1;
    }

    int enter(int node) {
        return NodeNet::visits_of(nodes[node].add(1, -NodeNet::SCALE));
    }

    void backprop(int node, float value) {
        int score = int(std::lround(value * NodeNet::SCALE));
        bool changed = nodes[node].proven != 0;

        while (node != -1) {
            nodes[node].add(0, score + NodeNet::SCALE);
            score = -score;
            node = nodes[node].parent;

            if (node != -1 && changed) {
                update_proven(node);
                changed = nodes[node].proven != 0;
            }
        }
    }

    void worker(const Board &board, int sims) {
        for (int i = 0; i < sims; i++) {
            if (nodes[root].proven != 0 || stop) return;

            int node = root;

            Board copy = board;
            int before = enter(node);

            while (true) {
                if (nodes[node].state != NodeNet::READY) {
                    if (copy.ended() || before < EXPAND_AFTER) break;
                    expand(node, copy);
                    if (nodes[node].state != NodeNet::READY) break;
                }

                int child = pick_child(node);
                if (child == -1) break;

                node = child;
                if (nodes[node].child_count) {
                    __builtin_prefetch(&nodes[nodes[node].first_child]);
                }
                before = enter(node);
                copy.play(nodes[node].move / 9, nodes[node].move % 9);
            }

            float value;
            if (copy.won_big_game()) {
                nodes[node].proven = 1;
                value = 1;
            } else if (copy.draw_big_game()) {
                value = 0;
            } else {
                value = -evaluate(*net, copy, &base);
            }
            backprop(node, value);
        }
    }

    int find_root(const Board &board) {
        if (used == 0) return -1;
        if (board == last_board) return root;

        for (int i = 0; i < nodes[root].child_count; i++) {
            int child = nodes[root].first_child + i;
            Board after_one = last_board;
            after_one.play(nodes[child].move / 9, nodes[child].move % 9);
            if (after_one == board) return child;

            for (int j = 0; j < nodes[child].child_count; j++) {
                int grandchild = nodes[child].first_child + j;
                Board after_two = after_one;
                after_two.play(nodes[grandchild].move / 9, nodes[grandchild].move % 9);
                if (after_two == board) return grandchild;
            }
        }
        return -1;
    }

    void keep_only(int new_root) {
        std::vector<int> order = {new_root};
        std::vector<int> first = {}, parent = {-1};

        for (size_t i = 0; i < order.size(); i++) {
            const NodeNet &old = nodes[order[i]];
            first.push_back(old.child_count ? (int)order.size() : -1);
            for (int c = 0; c < old.child_count; c++) { //this language
                order.push_back(old.first_child + c);
                parent.push_back(i);
            }
        }

        std::vector<NodeNet> kept(order.size());
        for (size_t i = 0; i < order.size(); i++) {
            kept[i].copy_from(nodes[order[i]]);
            kept[i].first_child = first[i];
            kept[i].parent = parent[i];
        }
        for (size_t i = 0; i < kept.size(); i++) {
            nodes[i].copy_from(kept[i]);
        }

        used = (int)kept.size();

        root = 0;

        full = false;
    }

    void set_room(size_t room) {
        std::vector<NodeNet> fresh(room);
        for (int i = 0; i < used; i++) {
            fresh[i].copy_from(nodes[i]);
        }
        nodes.swap(fresh);
    }


    void move_root(int new_root) {
        nodes[new_root].parent = -1;
        root = new_root;
        full = false;
    }

    size_t bytes() const { return nodes.size() * sizeof(NodeNet); }

    void forget() {
        used = 0;
        std::vector<NodeNet>().swap(nodes);
    }

    void search(const Board &board, int sims) {
        if (nodes.empty()) set_room(1);
        int found = find_root(board);
        if (found == -1) reset();
        else if (found != root) move_root(found);

        last_board = board;
        make_base(*net, board, base);

        size_t cap = grows ? 80'000'000 : nodes.size();
        size_t needed = std::min<size_t>(size_t(sims) * 6 + 2000, cap);
        if (used + needed > nodes.size()) { 
            keep_only(root);
        }
        if (grows && used + needed > nodes.size()) {
            set_room(std::min<size_t>(std::max(used + needed, nodes.size() * 2), cap));
        }

        int use = std::clamp(sims / thread_looks_value, 1, threads);
        if (use == 1) return worker(board, sims);

        std::vector<std::jthread> pool;
        for (int i = 0; i < use; i++) {
            pool.emplace_back([&] { worker(board, sims / use); });
        }
    }

    int best_move_so_far() {
        int best = -1;
        
        for (int i = 0; i < nodes[root].child_count; i++) {
            int index = nodes[root].first_child + i;
            NodeNet &child = nodes[index];
            if (child.proven == 1) return child.move;

            bool better = best == -1 || (child.proven == 0 && nodes[best].proven == -1) || (child.proven == nodes[best].proven && child.visits() > nodes[best].visits());
            if (better) best = index;
        }
        return best == -1 ? -1 : nodes[best].move;
    }

    int best_move(const Board &board, int sims) {
        search(board, sims);
        return best_move_so_far();
    }

    void play_best_move(Board &game, int sims) {
        int move = best_move(game, sims);
        game.play(move / 9, move % 9);
    }
};



