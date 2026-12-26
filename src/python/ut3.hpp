#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>
#include "bots/mcts_net.hpp"
#include "bots/net.hpp"
#include "core/uttt.hpp"

struct Thoughts {
    int best = -1;
    float eval = 0;
    int solved = 0;
    float share[81] = {};
    float score[81] = {};
    int proven[81] = {};
};

struct UT3;


struct Office {
    std::mutex lock;
    std::condition_variable work, done;
    std::deque<UT3*> queue;
    std::vector<UT3*> games;
    std::vector<std::thread> workers;
    std::map<std::string, std::shared_ptr<const Net>> nets;
    size_t memory_limit = 1'000'000'000;
    int wanted_workers = 2;
    long long clock = 0;
    bool closing = false;

    std::shared_ptr<const Net> get_net(const std::string &path) {
        std::lock_guard guard(lock);
        auto &net = nets[path];
        if (!net) {
            try { net = std::make_shared<const Net>(load_net(path.c_str())); }
            catch (...) { nets.erase(path); throw; }
        }
        return net;
    }

    void work_loop();
    void start_workers();
    void make_room();
    void close();
};


inline Office &office() {
    static Office *the_office = new Office;
    return *the_office;

    }

struct UT3 {
    enum State { IDLE, WAITING, THINKING };

    std::shared_ptr<const Net> net;
    MctsNet bot;
    Board board;
    std::vector<Board> before;
    std::vector<int> history;
    int looks;

    State state = IDLE;
    int looks_now = 0;
    long long last_used = 0;
    Thoughts thoughts;

    UT3(const std::string &path, int looks) : net(office().get_net(path)), bot(*net, 1, sizeof(NodeNet)), looks(looks) {
        check_looks(looks);
        bot.grows = true;
        std::lock_guard guard(office().lock);
        office().games.push_back(this);
    }

    ~UT3() {
        stop();
        std::lock_guard guard(office().lock);
        std::erase(office().games, this);
    }


    UT3(const UT3 &) = delete;
    UT3 &operator=(const UT3 &) = delete;

    static void check_looks(int looks) {
        if (looks < 1 || looks > 50'000'000) throw std::invalid_argument("looks must be 1 to 50000000");
    }


    void need_idle() const {
        if (state != IDLE) throw std::runtime_error("the bot is still thinking about this game");
    }

    bool is_legal(int move) {
        return move >= 0 && move < 81 && !board.ended() && board.is_legal(move / 9, move % 9);
    }

    int winner() { return board.state(); }

    void move(int move) {
        std::lock_guard guard(office().lock);
        need_idle();
        if (board.ended()) throw std::invalid_argument("the game is over");
        if (!is_legal(move)) throw std::invalid_argument("illegal move: " + std::to_string(move));

        before.push_back(board);
        history.push_back(move);
        board.play(move / 9, move % 9);
        thoughts.best = -1;
        if (board.ended()) bot.forget();
    }

    void undo() {
        std::lock_guard guard(office().lock);
        need_idle();
        if (before.empty()) throw std::invalid_argument("nothing to undo");
        board = before.back();
        before.pop_back();
        history.pop_back();
        thoughts.best = -1;
    }

    void reset() {
        std::lock_guard guard(office().lock);
        need_idle();
        board = Board();
        before.clear();
        history.clear();
        thoughts = Thoughts();
        bot.forget();
    }



    void think(int how_many) {
        check_looks(how_many);
        std::lock_guard guard(office().lock);
        need_idle();
        if (board.ended()) throw std::invalid_argument("the game is over");

        looks_now = std::max(how_many, 2);
        bot.stop = false;
        thoughts.best = -1;
        state = WAITING;
        office().queue.push_back(this);
        office().start_workers();
        office().work.notify_one();
    }

    bool busy() {
        std::lock_guard guard(office().lock);
        return state != IDLE;
    }

    void wait() {
        std::unique_lock guard(office().lock);
        office().done.wait(guard, [&] { return state == IDLE; });
    }



    void stop() {
        std::unique_lock guard(office().lock);
        if (state == WAITING) {
            std::erase(office().queue, this);
            state = IDLE;
            office().done.notify_all();
        }
        bot.stop = true;
        office().done.wait(guard, [&] { return state == IDLE; });
    }

    Thoughts read_mind() {
        Thoughts t;
        const NodeNet &root = bot.nodes[bot.root];
        int side = board.turn == X ? 1 : -1;

        t.best = bot.best_move_so_far();
        t.solved = -root.proven * side;
        t.eval = t.solved ? t.solved : root.visits() ? -root.score() / root.visits() * side : 0;

        std::fill(std::begin(t.score), std::end(t.score), NAN);
        double total = 0;
        for (int i = 0; i < root.child_count; i++) {
            total += bot.nodes[root.first_child + i].visits();
        }

        for (int i = 0; i < root.child_count; i++) {
            const NodeNet &child = bot.nodes[root.first_child + i];
            t.proven[child.move] = child.proven;
            if (!child.visits()) continue;
            t.share[child.move] = child.visits() / total;
            t.score[child.move] = child.proven ? float(child.proven) : child.score() / child.visits();
        }

        return t;
    }
};

inline void Office::start_workers() {
    while ((int)workers.size() < wanted_workers && !closing) {
        workers.emplace_back([this] { work_loop(); });
    }
}

inline void Office::work_loop() {
    std::unique_lock guard(lock);
    while (true) {

        work.wait(guard, [&] { return closing || !queue.empty(); });
        if (closing) return;

        UT3 *game = queue.front();
        queue.pop_front();
        game->state = UT3::THINKING;
        guard.unlock();

        Thoughts thoughts;
        try {
            game->bot.search(game->board, game->looks_now);
            thoughts = game->read_mind();
            game->bot.keep_only(game->bot.root);
            game->bot.set_room(game->bot.used);
        } catch (const std::bad_alloc &) {
            game->bot.forget();
        }

        guard.lock();
        game->thoughts = thoughts;
        game->state = UT3::IDLE;
        game->last_used = ++clock;
        make_room();
        done.notify_all();
    }

}


inline void Office::make_room() {
    size_t total = 0;
    for (UT3 *game : games)
        if (game->state == UT3::IDLE) total += game->bot.bytes();

    while (total > memory_limit) {
        UT3 *oldest = nullptr;
        for (UT3 *game : games)
            if (game->state == UT3::IDLE && game->bot.bytes() && (!oldest || game->last_used < oldest->last_used)) oldest = game;
        if (!oldest) return;
        total -= oldest->bot.bytes();
        oldest->bot.forget();
    }
}

inline void Office::close() {
    {

        std::lock_guard guard(lock);
        closing = true;
        for (UT3 *game : queue) {
            game->state = UT3::IDLE;
        }
        queue.clear();
        for (UT3 *game : games) {
            game->bot.stop = true;
        }
    }
    work.notify_all();
    done.notify_all();
    for (std::thread &worker : workers) {
        worker.join();
    }
    workers.clear();










}


