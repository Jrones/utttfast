#pragma once

#include <random>
#include "uttt.hpp"

std::mt19937 rng(std::random_device{}());

inline void random_move(Board &board) {
    Moves moves = board.legal_moves();
    int move = moves.list[rng() % moves.count];
    board.play(move / 9, move % 9);

}