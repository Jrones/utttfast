#pragma once

#include <algorithm>
#include <thread>
#include "mcts.hpp"

struct MctsSquad {
    std::vector<Mcts> bots;

    explicit MctsSquad(int threads) : bots(threads) {}

    void play_best_move(Board &game, int sims_each = 100000) {
        int move = best_move(game, sims_each);
        game.play(move / 9, move % 9);
    }

    int best_move(Board board, int sims_each) {
        {
            std::vector<std::jthread> threads;
            for (Mcts &bot : bots) {
                threads.emplace_back([&bot, board, sims_each] { bot.search(board, sims_each); }); 
            }
        }

        int visits[81] = {};
        for (Mcts &bot : bots) {
            Node &root = bot.tree[0];
            for (int i = 0; i < root.child_count; i++) {
                Node &child = bot.tree[root.first_child + i];
                visits[child.move] += child.visits;
            }
        }

        return std::max_element(visits, visits + 81) - visits;
    }
};