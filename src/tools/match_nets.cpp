// match_nets.exe [net A] [net B] [looks for B] [games] [games at once] [curiosity A] [curiosity B]
// curiosity 0 = default for that net  

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include "bots/mcts_net.hpp"
#include "core/rng.hpp"

double now() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

void set_curiosity(MctsNet& bot, double curiosity) {
    if (curiosity > 0) (bot.net->has_moves ? bot.move_curiosity : bot.curiosity) = curiosity;
}

int main(int argc, char** argv) {
    if (argc < 3) {
        std::printf("usage: match_nets [net A] [net B] [looks for B] [games] [games at once] [curiosity A] [curiosity B]\n");
        return 1;
    }
    std::string name_a = argv[1], name_b = argv[2];
    int looks = argc > 3 ? std::atoi(argv[3]) : 20000;
    int games = argc > 4 ? std::atoi(argv[4]) : 1000;
    int at_once = argc > 5 ? std::atoi(argv[5]) : 20;
    double curiosity_a = argc > 6 ? std::atof(argv[6]) : 0;
    double curiosity_b = argc > 7 ? std::atof(argv[7]) : 0;


    const Net net_a = load_net(("data/nets/" + name_a + ".bin").c_str());
    const Net net_b = load_net(("data/nets/" + name_b + ".bin").c_str());


    bool same_size = net_a.has_moves == net_b.has_moves && net_a.layers.size() == net_b.layers.size();
    for (size_t l = 0; same_size && l < net_a.layers.size(); l++) {
        same_size = net_a.layers[l].out == net_b.layers[l].out;
    }

    std::printf("%s%s against %s%s, %d looks per move for %s %s %s\n", name_a.c_str(), net_a.has_moves ? " (suggests moves)" : "", name_b.c_str(), net_b.has_moves ? " (suggests moves)" : "", looks, name_b.c_str(), same_size ? "and for" : "and the same time for", name_a.c_str());

    std::atomic<int> next_game = 0;
    std::mutex lock;
    int wins = 0, draws = 0, losses = 0;
    double time_a = 0, time_b = 0, looks_total = 0;
    long long moves_a = 0, moves_b = 0;
    double looks_a = looks;

    auto worker = [&] {
        MctsNet a(net_a, 1, 100'000'000);
        MctsNet b(net_b, 1, 100'000'000);
        set_curiosity(a, curiosity_a);
        set_curiosity(b, curiosity_b);

        while (true) {

            int id = next_game++;
            if (id >= games) return;


            Rng opening(id / 2 * 7919 + 12345);
            for (int i = 0; i < 10; i++) {
                opening.next();
            }

            Board game;
            for (int i = 0; i < 6; i++) {
                Moves moves = game.legal_moves();
                int move = moves.list[opening.below(moves.count)];
                game.play(move / 9, move % 9);
            }

            int a_side = id % 2 ? X : O;

            int my_looks;

            {
                std::lock_guard guard(lock);
                my_looks = int(looks_a);
            }
            double my_time_a = 0, my_time_b = 0;
            int my_moves_a = 0, my_moves_b = 0;

            while (!game.ended()) {
                double began = now();
                if (game.turn == a_side) {
                    a.play_best_move(game, my_looks);
                    my_time_a += now() - began;
                    my_moves_a++;
                } else {
                    b.play_best_move(game, looks);
                    my_time_b += now() - began;
                    my_moves_b++;
                }
            }

            std::lock_guard guard(lock);
            if (!game.won_big_game()) draws++;
            else if ((game.turn ^ 1) == a_side) wins++;
            else losses++;

            time_a += my_time_a; moves_a += my_moves_a;
            time_b += my_time_b; moves_b += my_moves_b;
            looks_total += double(my_looks) * my_moves_a;
            if (!same_size) looks_a = (looks_total / moves_a) * (time_b / moves_b) / (time_a / moves_a);

            int played = wins + draws + losses;
            if (played % 50 == 0 || played == games) {
                double score = (wins + 0.5 * draws) / played;
                double spread = std::sqrt((wins + 0.25 * draws) / played - score * score);
                double luck = 200 * spread / std::sqrt(played);
                std::printf("%5d   %s %d   %s %d   draws %d   %s scores %.1f%% (+-%.1f)   ms per move %.0f / %.0f   looks %.0f\n", played, name_a.c_str(), wins, name_b.c_str(), losses, draws, name_a.c_str(), 100 * score, luck, 1000 * time_a / moves_a, 1000 * time_b / moves_b, looks_total / moves_a);
                std::fflush(stdout);
            }
        }
    };

    std::vector<std::jthread> pool;
    for (int i = 0; i < at_once; i++) {
        pool.emplace_back(worker);
    }






}






