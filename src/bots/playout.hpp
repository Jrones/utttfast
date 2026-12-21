#pragma once

#include <bit>
#include <cstdint>
#include <immintrin.h>
#include "core/uttt.hpp"
#include "core/rng.hpp"

inline int nth_bit(uint32_t mask, int n) {
    return std::countr_zero(_pdep_u32(1u << n, mask)); //wtf
}

inline int playout(const Board &board, Rng &rng) {
    constexpr uint32_t ALL = 0b111111111;

    uint16_t cells[2][9];
    uint32_t won[2] = {board.game[O][9], board.game[X][9]};
    uint32_t closed = won[O] | won[X];

    for (int s = 0; s < 9; s++) {
        cells[O][s] = board.game[O][s];
        cells[X][s] = board.game[X][s];
        if ((cells[O][s] | cells[X][s]) == ALL) closed |= 1u << s;
    }

    if (is_win(won[X])) return 1;
    if (is_win(won[O])) return -1;
    if (closed == ALL) return 0;

    int turn = board.turn;
    int s = board.subgame;

    while (true) {
        int pick = -1;
        if (s == 9) {
            int total = 0;
            for (uint32_t open = ~closed & ALL; open; open &= open - 1) {
                int i = std::countr_zero(open);
                total += 9 - std::popcount(uint32_t(cells[O][i] | cells[X][i]));
            }

            pick = rng.below(total);
            for (uint32_t open = ~closed & ALL; ; open &= open - 1) {
                s = std::countr_zero(open);
                int count = 9 - std::popcount(uint32_t(cells[O][s] | cells[X][s]));
                if (pick < count) break;
                pick -= count;
            }
        }

        uint32_t empty = ~(cells[O][s] | cells[X][s]) & ALL;
        if (pick == -1) pick = rng.below(std::popcount(empty));
        int cell = nth_bit(empty, pick);

        cells[turn][s] |= 1u << cell;

        bool subgame_won = is_win(cells[turn][s]);
        if (subgame_won || (cells[O][s] | cells[X][s]) == ALL) {
            closed |= 1u << s;

            if (subgame_won) {
                won[turn] |= 1u << s;
                if (is_win(won[turn])) return turn == X ? 1 : -1;
            }
            if (closed == ALL) return 0;
        }

        turn ^= 1;
        s = (closed >> cell) & 1 ? 9 : cell;
    }
}