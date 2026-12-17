#pragma once

#include <random>
#include "uttt.hpp"
#include "rng.hpp"

inline void random_move(Board &board, Rng &rng) {
    if (board.subgame != 9) {
        int s = board.subgame;
        uint16_t cells = board.empty_cells(s);

        int skip = rng.below(std::popcount(cells));
        while (skip--) cells &= cells - 1;

        board.play(s, std::countr_zero(cells));
        return;
    }

    Moves moves = board.legal_moves();
    int move = moves.list[rng.below(moves.count)];
    board.play(move / 9, move % 9);
}



int8_t playout_random(Board game, Rng &rng, int8_t me = 1) {
    while (!game.ended()) {
        random_move(game, rng);
    }
    
    return game.state() * me;
}

// int8_t best_random_move(Board &master_game, Rng &rng, int max_sim_moves = 100000) {
//     Moves moves = master_game.legal_moves();

//     int8_t best = moves.list[0];
//     int8_t me = master_game.turn == X ? 1 : -1;
//     int best_score = -max_sim_moves;

//     for (int move_i = 0; move_i < moves.count; move_i++) {
//         Board copy = master_game;
//         int move = moves.list[move_i];
//         copy.play(move / 9, move % 9);
  
//         int score = 0;

//         for (int s_id = 0; s_id < max_sim_moves / moves.count; s_id++) {
//             score += playout_random(copy, rng, me);
//         }

//         if (score > best_score) {
//             best_score = score;
//             best = move;
//         }
//     }

//     return best;
// }

// void play_best_random_move(Board &board, Rng &rng, int max_sim_moves = 100000) {
//     int move = best_random_move(board, rng, max_sim_moves);
//     board.play(move / 9, move % 9);
// }