#pragma once

#include <print>
#include <algorithm>
#include <cstdint>
#include <string>
#include <bit>
#include <array>

struct Moves {
    uint8_t list[81];
    int count = 0;

    void add(int s, int cell) {
        list[count++] = s * 9 + cell;
    }

    void add_mask(int s, uint16_t cells) {
        while (cells) {
            add(s, std::countr_zero(cells));
            cells &= cells - 1;
        }
    }
};

constexpr uint16_t WINS[8] = {
    0b000000111, 0b000111000, 0b111000000,
    0b001001001, 0b010010010, 0b100100100,
    0b100010001, 0b001010100
};


constexpr bool check_win(uint16_t mask) {
    for (uint16_t w : WINS)
        if ((mask & w) == w) return true;
    return false;
}

constexpr auto WIN_TABLE = [] {
    std::array<bool, 512> table{};
    for (int mask = 0; mask < 512; mask++)
        table[mask] = check_win(mask);
    return table;
}();

constexpr bool is_win(uint16_t mask) {
    return WIN_TABLE[mask];
}

constexpr int O = 0;
constexpr int X = 1;

struct Board {
    uint16_t game[2][10] = {};
    uint8_t subgame = 9;
    uint8_t turn = X;

    bool operator==(const Board &other) const = default;

    

    void show_board() {
        constexpr int PAD = 1;
        constexpr int STRIDE = 3 + 2 * PAD + 1;
        constexpr int SIZE = 3 * STRIDE + 1;
        char screen[SIZE][SIZE];

        for (auto& row : screen)
            std::ranges::fill(row, ' ');

        bool free_move = subgame == 9;
        int top  = free_move ? 0 : (subgame / 3) * STRIDE;
        int left = free_move ? 0 : (subgame % 3) * STRIDE;
        int last = free_move ? SIZE - 1 : STRIDE;

        for (int i = 0; i <= last; i++) {
            screen[top][left + i] = '#';
            screen[top + last][left + i] = '#';
            screen[top + i][left] = '#';
            screen[top + i][left + last] = '#';
        }

        for (int s = 0; s < 9; s++) {
            for (int cell = 0; cell < 9; cell++) {
                int row = 1 + PAD + (s / 3) * STRIDE + cell / 3;
                int col = 1 + PAD + (s % 3) * STRIDE + cell % 3;

                char c = '.';
                if ((game[1][s] >> cell) & 1) c = 'X';
                else if ((game[0][s] >> cell) & 1) c = 'O';
                screen[row][col] = c;
            }
        }

        for (auto& row : screen) {
            std::string line;
            for (char c : row) {
                line += c;
                line += (c == '#') ? '#' : ' ';
            }
            std::println("{}", line);
        }
    }

    bool is_closed(int s) {
        bool won  = ((game[0][9] | game[1][9]) >> s) & 1;
        bool full = (game[0][s] | game[1][s]) == 0b111111111;
        return won || full;
    }

    bool occupied_cell(int s, int cell) {
        return ((game[0][s] | game[1][s]) >> cell) & 1;
    }

    bool is_legal(int s, int cell) {
        if (s < 0 || s > 8) return false;
        if (cell < 0 || cell > 8) return false;
        if (subgame != 9 && s != subgame) return false;

        return !is_closed(s) && !occupied_cell(s, cell);
    }

    void play(int s, int cell) {
        game[turn][s] |= 1 << cell;

        if (is_win(game[turn][s])) {
            game[turn][9] |= 1 << s;
        }

        turn ^= 1;
        subgame = cell;

        if (is_closed(subgame)) {
            subgame = 9;
        }
    }


    bool press(int n) {
        if (n < 0 || n > 8) return false;

        if (subgame == 9) {
            if (is_closed(n)) return false;
            subgame = n;
            return true;
        }

        if (!is_legal(subgame, n)) return false;
        play(subgame, n);
        return true;
    }

    int8_t state() {
        if (is_win(game[0][9])) return -1;
        if (is_win(game[1][9])) return 1;
        return 0;
    }

    bool won_big_game() {
        return is_win(game[turn^1][9]);
    }

    bool draw_big_game() {
        for (int s = 0; s < 9; s++)
            if (!is_closed(s)) return false;
        return true;
    }

    bool ended() {
        return won_big_game() || draw_big_game();
    }

    uint16_t empty_cells(int s) {
        return ~(game[X][s] | game[O][s]) & 0b111111111;
    }

    Moves legal_moves() {
        Moves moves;

        if (subgame != 9) {
            moves.add_mask(subgame, empty_cells(subgame));
            return moves;
        }
        for (int s = 0; s < 9; s++) {
            if (!is_closed(s)) moves.add_mask(s, empty_cells(s));
        }

        return moves;
    }
};

