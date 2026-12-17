#pragma once

#include <cstdint>

// one flashcard: a position, and how good it was
// everything is seen from the player whose turn it is
struct Sample {
    uint16_t game[2][10];   // same layout as Board
    uint8_t  subgame;       // 0-8 = forced, 9 = free move
    uint8_t  turn;          // 0 = O, 1 = X
    float    score;         // what the search thought, -1 to +1
    int8_t   result;        // how the game ended: +1 won, 0 draw, -1 lost
    int8_t   proven;        // +1 / -1 if the solver knew for sure, else 0
    uint16_t visits[81];    // share of the search per move, all together ~65535
};

static_assert(sizeof(Sample) == 212, "the Python side expects exactly this layout");