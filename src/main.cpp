#include <iostream>
#include <print>
#include "uttt.hpp"

int main() {
    Board game;
    while (true) {
        game.show_board();

        int n;
        std::print("{} pick {} 1-9: ",
            game.turn == X ? 'X' : 'O',
            game.subgame == 9 ? "subgame" : "cell");
        if (!(std::cin >> n)) break;

        if (!game.press(n - 1)) {
            std::println("nope");
            continue;
        }

        if (game.won_big_game()) {
            game.show_board();
            std::print("{} won the game.", game.turn == (X^1) ? 'X' : 'O');
            break;
        }
        if (game.draw_big_game()) {
            game.show_board();
            std::println("Draw.");
            break;
        }
    }
}