#pragma once

#include <random>
#include "uttt.hpp"

std::mt19937 rng(std::random_device{}());

inline void random_move(Board &board) {
    Moves moves = board.legal_moves();
    int move = moves.list[rng() % moves.count];
    board.play(move / 9, move % 9);
}

const int max_sim_moves = 1000000;

int8_t playout_random(Board game, int8_t me = 1) {
    while (!game.ended()) {
        random_move(game);
    }

    return game.state() * me;
}

void best_random_move(Board &master_game) {
    Moves moves = master_game.legal_moves();

    int best = moves.list[0];
    int8_t me = master_game.turn == X ? 1 : -1;
    int best_score = -max_sim_moves;

    for (int move_i = 0; move_i < moves.count; move_i++) {
        Board copy = master_game;
        int move = moves.list[move_i];
        copy.play(move / 9, move % 9);
  
        int score = 0;

        for (int s_id = 0; s_id < max_sim_moves / moves.count; s_id++) {
            score += playout_random(copy, me);
        }

        if (score > best_score) {
            best_score = score;
            best = move;
        }
    }

    master_game.play(best / 9, best % 9);
}