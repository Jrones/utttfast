//generate [hours] [sims] [threads] [max GB] [net] [curiosity]

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <format>
#include <mutex>
#include <print>
#include <string>
#include <thread>
#include <vector>
#include "bots/mcts_net.hpp"
#include "core/rng.hpp"
#include "core/uttt.hpp"
#include "training/sample.hpp"

constexpr int MIN_RANDOM_MOVES = 2;
constexpr int MAX_RANDOM_MOVES = 34;

Board random_opening(Rng &rng) {
    while (true) {
        Board board;
        int count = MIN_RANDOM_MOVES + rng.below(MAX_RANDOM_MOVES - MIN_RANDOM_MOVES + 1);

        for (int i = 0; i < count && !board.ended(); i++) {
            Moves moves = board.legal_moves();
            int move = moves.list[rng.below(moves.count)];
            board.play(move / 9, move % 9);
        }
        if (!board.ended()) return board;
    }
}

Sample make_sample(const Board &board, MctsNet &bot, int chosen_move) {
    Sample sample = {};
    for (int p = 0; p < 2; p++)
        for (int i = 0; i < 10; i++) sample.game[p][i] = board.game[p][i];
    sample.subgame = board.subgame;
    sample.turn = board.turn;

    const NodeNet &root = bot.nodes[bot.root];
    sample.proven = -root.proven;
    sample.score = sample.proven ? sample.proven : -float(root.score()) / root.visits();

    if (sample.proven == 1) {
        sample.visits[chosen_move] = 65535;
        return sample;
    }

    int64_t total = 0;
    for (int i = 0; i < root.child_count; i++) {
        total += bot.nodes[root.first_child + i].visits();
    }
    
    for (int i = 0; i < root.child_count; i++) {
        const NodeNet &child = bot.nodes[root.first_child + i];
        sample.visits[child.move] = child.visits() * int64_t(65535) / total;
    }
    return sample;
}

int main(int argc, char **argv) {
    double hours = argc > 1 ? std::atof(argv[1]) : 8;
    int sims = argc > 2 ? std::atoi(argv[2]) : 20000;
    int threads = argc > 3 ? std::atoi(argv[3]) : std::thread::hardware_concurrency();
    double max_gb = argc > 4 ? std::atof(argv[4]) : 10;

    std::string name = argc > 5 ? argv[5] : "moves2";
    double curiosity = argc > 6 ? std::atof(argv[6]) : 0;

    if (hours <= 0 || sims < 1000 || threads < 1 || max_gb <= 0 || curiosity < 0) {
        std::println("usage: generate [hours] [sims, at least 1000] [threads] [max GB] [net] [curiosity]");
        return 1;
    }

    const Net net = load_net(("data/nets/" + name + ".bin").c_str());

    std::filesystem::create_directories("data/games");
    std::string path = std::format("data/games/net_games_{}_{}.bin", name, (long long)std::time(nullptr));
    FILE *file = std::fopen(path.c_str(), "wb");
    if (!file) {
        std::println("can't write to {}", path);
        return 1;
    }
    std::println("{}{}, curiosity {}", name, net.has_moves ? " (suggests moves)" : "", curiosity > 0 ? std::format("{}", curiosity) : "normal");
    std::println("{} hours or {} GB, {} sims per move, {} threads -> {}", hours, max_gb, sims, threads, path);

    auto start = std::chrono::steady_clock::now();
    auto seconds = [&] {
        return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    };

    std::mutex lock;
    long long games = 0, positions = 0, solved = 0, x_wins = 0, o_wins = 0;
    double last_print = 0;
    bool failed = false;
    std::atomic<bool> stop = false;

    auto worker = [&] {
        MctsNet bot(net, 1, 64'000'000); //64mb
        if (curiosity > 0) (net.has_moves ? bot.move_curiosity : bot.curiosity) = curiosity;
        Rng rng;
        std::vector<Sample> samples;

        while (!stop && seconds() < hours * 3600) {
            Board board = random_opening(rng);
            samples.clear();

            while (!board.ended()) {
                int move = bot.best_move(board, sims);
                samples.push_back(make_sample(board, bot, move));
                board.play(move / 9, move % 9);
            }


            int winner = board.state();
            int game_solved = 0;
            for (Sample &sample : samples) {
                sample.result = sample.turn == X ? winner : -winner;
                game_solved += sample.proven != 0;
            }
            std::lock_guard guard(lock);
            if (failed) return;
            if (std::fwrite(samples.data(), sizeof(Sample), samples.size(), file) != samples.size()
                || std::fflush(file) != 0) {
                std::println("writing failed, is the disk full?");
                failed = true;
                stop = true;
                return;
            }

            games++;
            positions += samples.size();
            solved += game_solved;
            if (positions * sizeof(Sample) >= max_gb * 1e9) stop = true;
            if (winner == 1) x_wins++;
            if (winner == -1) o_wins++;

            if (seconds() - last_print > 10) {
                last_print = seconds();
                std::println("{:5.2f} h   {} games   {} positions ({:.0f}/s, {:.0f}% solved)   {:.2f} GB   X {:.0f}%  O {:.0f}%  draw {:.0f}%", last_print / 3600, games, positions, positions / last_print, 100.0 * solved / positions, positions * sizeof(Sample) / 1e9, 100.0 * x_wins / games, 100.0 * o_wins / games, 100.0 * (games - x_wins - o_wins) / games);
            }
        }
    };

    {
        std::vector<std::jthread> pool;
        for (int i = 0; i < threads; i++) pool.emplace_back(worker);
    }

    std::fclose(file);
    std::println("done: {} games, {} positions, {:.2f} GB in {}", games, positions, positions * sizeof(Sample) / 1e9, path);
    return failed ? 1 : 0;
}
