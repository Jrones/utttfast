#include <iostream>
#include <print>
#include "uttt.hpp"
#include "bot.hpp"
#include "mcts.hpp"
// #include "mcts_squad.hpp"

// #include "hidden/arena.hpp"

int main() {
    Board game;
    Mcts mcts;
    Mcts mcts2;

    while (!game.ended()) {
        game.show_board();

        if (game.turn == X) {
            mcts2.play_best_move(game, 1000000);
            continue;
        } 
        // if (game.turn == X) {
        //     mcts.play_best_move(game, 10000);
        //     continue;
        // }

        int n;
        std::print("{} pick {} 1-9: ", game.turn == X ? 'X' : 'O', game.subgame == 9 ? "subgame" : "cell");
        if (!(std::cin >> n)) return 0;

        if (!game.press(n - 1)) std::println("nope");
    }

    game.show_board();
    if (game.won_big_game()) {
        std::println("{} won the game.", game.turn == O ? 'X' : 'O');
    } else {
        std::println("Draw.");
    }



}