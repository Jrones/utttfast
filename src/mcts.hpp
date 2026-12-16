#pragma once
#include <cstdint>
#include <vector>
#include "uttt.hpp"
#include "bot.hpp"
#include <cmath>
#include "rng.hpp"

struct Node {
    int parent = -1;
    int first_child = -1;
    int visits = 0;
    int score = 0;
    uint8_t child_count = 0;
    uint8_t move = 0;
};


struct alignas(64) Mcts {
    Rng rng;
    std::vector<Node> tree;
    double curiosity = 1.4;

    void expand(int node, Board &board) {
        Moves moves = board.legal_moves();

        tree[node].first_child = tree.size();
        tree[node].child_count = moves.count;

        for (int m = 0; m < moves.count; m++) {
            Node branch;
            branch.parent = node;
            branch.move = moves.list[m];

            tree.push_back(branch);
        }

    }

    void backprop(int node, int result, int mover) {
        while (node != -1) {
            tree[node].visits++;
            tree[node].score += result * mover;

            mover = -mover;
            node = tree[node].parent;
        }
    }

    int pick_child(int node) {
        int best = -1;
        double best_value = -1e9;

        for (int i = 0; i < tree[node].child_count; i++) {
            int index = tree[node].first_child + i;
            Node &child = tree[index];
            if (child.visits == 0) return index;
            double value = double(child.score) / child.visits + curiosity * std::sqrt(std::log(tree[node].visits) / child.visits);;
            if (value > best_value) {
                best_value = value;
                best = index;
            }
        }

        return best;
    }

    int best_move(Board board, int sims = 100000) {
        search(board, sims);

        int best = tree[0].first_child;
        for (int i = 0; i < tree[0].child_count; i++) {
            int index = tree[0].first_child + i;
            if (tree[index].visits > tree[best].visits) best = index;
        }

        return tree[best].move;
    }

    void search(Board board, int sims) {
        tree.clear();
        tree.push_back(Node{});

        for (int i = 0; i < sims; i++) {
            int node = 0;
            Board copy = board;

            while (tree[node].child_count > 0) {
                node = pick_child(node);
                int move = tree[node].move;
                copy.play(move / 9, move % 9);
            }

            if (!copy.ended() && tree[node].visits > 0) {
                expand(node, copy);
                node = pick_child(node);
                int move = tree[node].move;
                copy.play(move / 9, move % 9);
            }

            int8_t result = playout_random(copy, rng, 1);
            int8_t mover = copy.turn == O ? 1 : -1;
            backprop(node, result, mover);
        }
    }

    void play_best_move(Board &game, int sims = 100000) {
        int move = best_move(game, sims);
        game.play(move / 9, move % 9);
    }
    
};

struct NodeSolver {
    int parent = -1;
    int first_child = -1;
    int visits = 0;
    int score = 0;
    uint8_t child_count = 0;
    uint8_t move = 0;
    int8_t proven = 0;
};

struct alignas(64) MctsSolver {
    Rng rng;
    std::vector<NodeSolver> tree;
    Board last_board;
    double curiosity = 1.0;

    int find_root(const Board &board) {
        if (tree.empty()) return -1;
        if (board == last_board) return 0;

        for (int i = 0; i < tree[0].child_count; i++) {
            int child = tree[0].first_child + i;
            Board after_one = last_board;
            after_one.play(tree[child].move / 9, tree[child].move % 9);
            if (after_one == board) return child;

            for (int j = 0; j < tree[child].child_count; j++) {
                int grandchild = tree[child].first_child + j;
                Board after_two = after_one;
                after_two.play(tree[grandchild].move / 9, tree[grandchild].move % 9);
                if (after_two == board) return grandchild;
            }
        }

        return -1;
    }

    void expand(int node, Board &board) {
        Moves moves = board.legal_moves();

        tree[node].first_child = tree.size();
        tree[node].child_count = moves.count;

        for (int m = 0; m < moves.count; m++) {
            NodeSolver branch;
            branch.parent = node;
            branch.move = moves.list[m];

            tree.push_back(branch);
        }

    }

    void update_proven(int node) {
        bool all_lost = true;

        for (int i = 0; i < tree[node].child_count; i++) {
            int p = tree[tree[node].first_child + i].proven;
            if (p == 1) {
                tree[node].proven = -1;
                return;
            }
            if (p != -1) all_lost = false;
        }

        if (all_lost) tree[node].proven = 1;
    }

    void backprop(int node, int result, int mover) {
        bool changed = tree[node].proven != 0;

        while (node != -1) {
            tree[node].visits++;
            tree[node].score += result * mover;
            mover = -mover;
            node = tree[node].parent;

            if (node != -1 && changed) {
                update_proven(node);
                changed = tree[node].proven != 0;
            }
        }
    }

    int pick_child(int node) {
        int best = -1;
        double best_value = -1e9;

        for (int i = 0; i < tree[node].child_count; i++) {
            int index = tree[node].first_child + i;
            NodeSolver &child = tree[index];
            if (child.proven == -1) continue;
            if (child.visits == 0) return index;
            double value = double(child.score) / child.visits + curiosity * std::sqrt(std::log(tree[node].visits) / child.visits);;
            if (value > best_value) {
                best_value = value;
                best = index;
            }
        }

        return best;
    }

    void search(Board board, int sims) {
        int found = find_root(board);
        if (found != -1) std::println("reusable: {} sims", tree[found].visits);

        tree.clear();
        tree.push_back(NodeSolver{});

        last_board = board;

        for (int i = 0; i < sims; i++) {
            int node = 0;
            Board copy = board;

            while (tree[node].child_count > 0) {
                node = pick_child(node);
                int move = tree[node].move;
                copy.play(move / 9, move % 9);
            }

            if (!copy.ended() && tree[node].visits > 0) {
                expand(node, copy);
                node = pick_child(node);
                int move = tree[node].move;
                copy.play(move / 9, move % 9);
            }

            if (copy.won_big_game()) tree[node].proven = 1;

            int8_t result = playout_random(copy, rng, 1);
            int8_t mover = copy.turn == O ? 1 : -1;
            backprop(node, result, mover);

            if (tree[0].proven != 0) break;
        }
    }

    int best_move(Board board, int sims = 100000) {
        search(board, sims);

        int best = -1;
        for (int i = 0; i < tree[0].child_count; i++) {
            int index = tree[0].first_child + i;
            NodeSolver &child = tree[index];

            if (child.proven == 1) return child.move;

            bool better = best == -1 || (child.proven == 0 && tree[best].proven == -1) || (child.proven == tree[best].proven && child.visits > tree[best].visits);
            if (better) best = index;
        }
        return tree[best].move;
    }



    void play_best_move(Board &game, int sims = 100000) {
        int move = best_move(game, sims);
        game.play(move / 9, move % 9);
    }
    
};


