// match_old.exe [net] [old sims] [net looks] [games] [threads]

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include "bots/mcts_net.hpp"
#include "bots/mcts_shared.hpp"

double now() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

int main(int argc, char** argv) {
    std::string name = argc > 1 ? argv[1] : "moves2";
    int old_sims     = argc > 2 ? std::atoi(argv[2]) : 20'000'000;
    int net_looks    = argc > 3 ? std::atoi(argv[3]) : 100'000;
    int games        = argc > 4 ? std::atoi(argv[4]) : 20;
    int threads      = argc > 5 ? std::atoi(argv[5]) : 24;

    const Net net = load_net(("data/nets/" + name + ".bin").c_str());

    int net_threads = net_looks < 500'000 ? 1 : threads;
    size_t net_memory = std::max<size_t>(200'000'000, size_t(net_looks) * 24 * 8);

    MctsNet net_bot(net, net_threads, net_memory);
    MctsShared old_bot(threads, 2'000'000'000);

    std::printf("%s: %d looks on %d threads   old bot: %d sims on %d threads\n", name.c_str(), net_looks, net_threads, old_sims, threads);

    int wins = 0, draws = 0, losses = 0;
    double net_time = 0, old_time = 0;
    int net_moves = 0, old_moves = 0;

    for (int id = 0; id < games; id++) {
        Rng opening(id / 2 * 7919 + 12345);
        for (int i = 0; i < 10; i++) opening.next();
        Board game;
        for (int i = 0; i < 4; i++) {
            Moves moves = game.legal_moves();
            int move = moves.list[opening.below(moves.count)];
            game.play(move / 9, move % 9);
        }
        int net_side = id % 2 ? X : O;

        int count = 4;
        while (!game.ended()) {
            double began = now();
            if (game.turn == net_side) {
                net_bot.play_best_move(game, net_looks);
                net_time += now() - began;
                net_moves++;
            } else {
                old_bot.play_best_move(game, old_sims);
                old_time += now() - began;
                old_moves++;
            }
            count++;
        }

        const char* result = "draw";
        if (!game.won_big_game())               draws++;
        else if ((game.turn ^ 1) == net_side)   wins++, result = "net wins";
        else                                    losses++, result = "old wins";

        std::printf("%3d  net is %c  %-8s in %d moves   net %d   old %d   draws %d   ms per move: net %.0f, old %.0f\n",
                    id + 1, net_side == X ? 'X' : 'O', result, count, wins, losses, draws,
                    1000 * net_time / net_moves, 1000 * old_time / old_moves);
        std::fflush(stdout);
    }
}
