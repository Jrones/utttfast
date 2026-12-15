#pragma once

#include <random>
#include "uttt.hpp"

inline int random_playout(Board board, std::mt19937& rng) {
    while (true) {
        Moves moves = board.legal_moves();
        // your turn
    }
}