#include <iostream>
#include <print>
#include "uttt.hpp"
#include "bot.hpp"

int main() {
    Board game;
    while (!game.ended()) {
        game.show_board();

        if (game.turn == O) {
            best_random_move(game, 500000);
            continue;
        } else if (game.turn == X) {
            best_random_move(game, 100000);
            continue;
        }
        
        // int n;
        // std::print("X pick {} 1-9: ", game.subgame == 9 ? "subgame" : "cell");
        // if (!(std::cin >> n)) return 0;

        // if (!game.press(n - 1)) std::println("nope");
    }

    game.show_board();
    if (game.won_big_game()) {
        std::println("{} won the game.", game.turn == O ? 'X' : 'O');
    } else {
        std::println("Draw.");
    }


}