// bench.exe [net] [games]
//benchmark the bots on threads games to get move perf

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include "bots/mcts_net.hpp"

#include "core/uttt.hpp"




int main(int argc, char **argv) {
    std::string name = argc > 1 ? argv[1] : "moves4w_768_32";
    int games = argc > 2 ? std::atoi(argv[2]) : 3;
    const Net net = load_net(("data/nets/" + name + ".bin").c_str());

    for (int looks : {10, 100, 1000, 5000, 20000, 100000, 500000}) {
        std::vector<double> times;
        for (int g = 0; g < games; g++) {
            MctsNet bot(net, 2, sizeof(NodeNet));
            bot.grows = true;
            Board game;
            while (!game.ended()) {
                auto start = std::chrono::steady_clock::now();
                int move = bot.best_move(game, looks);
                times.push_back(std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count());
                game.play(move / 9, move % 9);
            }
        }

        double total = 0;
        for (double t : times) {
            total += t;
        }
        std::sort(times.begin(), times.end());
        std::printf("%8d looks:  median %7.1f ms   slowest %7.1f ms   %6.0fk looks/s\n", looks, 1000 * times[times.size() / 2], 1000 * times.back(), looks * times.size() / total / 1000);
        std::fflush(stdout);
    }


}



