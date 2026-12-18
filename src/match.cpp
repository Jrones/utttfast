//   match.exe [net] [old sims] [games] [games at once] [curiosity]

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include "mcts_net.hpp"
#include "mcts_shared.hpp"

double now() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

int main(int argc, char** argv) {
    std::string name = argc > 1 ? argv[1] : "net_512_32";
    int old_sims = argc > 2 ? std::atoi(argv[2]) : 200000;
    int games = argc > 3 ? std::atoi(argv[3]) : 200;
    int at_once = argc > 4 ? std::atoi(argv[4]) : 12;
    double curiosity = argc > 5 ? std::atof(argv[5]) : 0.15;

    const Net net = load_net(("training/nets/" + name + ".bin").c_str());
    std::printf("%s (curiosity %.2f) against the old bot at %d sims\n", name.c_str(), curiosity, old_sims);

    std::atomic<int> next_game = 0;
    std::mutex lock;
    int wins = 0, draws = 0, losses = 0;
    double net_time = 0, old_time = 0, net_total = 0;
    long long net_moves = 0, old_moves = 0;

    auto worker = [&] {
        MctsNet net_bot(net, 1, 150'000'000);
        MctsShared old_bot(1, 150'000'000);
        net_bot.curiosity = curiosity;
        double net_sims = old_sims / 8.0;

        while (true) {
            int id = next_game++;
            if (id >= games) return;

            //give lobotomy opening
            Rng opening(id / 2 * 7919 + 12345);
            for (int i = 0; i < 10; i++) opening.next();
            Board game;
            for (int i = 0; i < 6; i++) {
                Moves moves = game.legal_moves();
                int move = moves.list[opening.below(moves.count)];
                game.play(move / 9, move % 9);
            }
            int net_side = id % 2 ? X : O;

            double my_net_time = 0, my_old_time = 0;
            int my_net_moves = 0, my_old_moves = 0;

            while (!game.ended()) {
                double began = now();
                if (game.turn == net_side) {
                    net_bot.play_best_move(game, int(net_sims));
                    my_net_time += now() - began;
                    my_net_moves++;
                } else {
                    old_bot.play_best_move(game, old_sims);
                    my_old_time += now() - began;
                    my_old_moves++;
                }
            }

            std::lock_guard guard(lock);
            if (!game.won_big_game()) draws++;
            else if ((game.turn ^ 1) == net_side) wins++;
            else losses++;

            net_time += my_net_time;   net_moves += my_net_moves;
            old_time += my_old_time;   old_moves += my_old_moves;
            net_total += net_sims * my_net_moves;

            double ratio = (my_old_time / my_old_moves) / (my_net_time / my_net_moves);
            net_sims *= std::clamp(ratio, 0.5, 2.0) * 0.3 + 0.7;

            int played = wins + draws + losses;
            if (played % 20 == 0 || played == games) {
                std::printf("%4d   net %d   old %d   draws %d   score %.1f%%   ms per move: net %.0f, old %.0f   net sims %.0f\n", played,wins, losses, draws, 100 * (wins + 0.5 * draws) / played, 1000 * net_time / net_moves, 1000 * old_time / old_moves, net_total / net_moves);
                std::fflush(stdout);
            }
        }
    };

    std::vector<std::jthread> pool;
    for (int i = 0; i < at_once; i++) {
        pool.emplace_back(worker);
    }
}