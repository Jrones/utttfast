#include <print>
#include "uttt.hpp"
// #include "mcts_squad.hpp"

// #include "hidden/arena.hpp"
#include <chrono>
#include "mcts_shared.hpp"
#include "mcts.hpp"
#include <iostream>

int main() {
    Board game;

    MctsShared monster(8);
    Mcts bully;

    while (!game.ended()) {
        game.show_board();

        if (game.turn == X) {
            monster.play_best_move(game, 20000000);
            continue;
        } 
        if (game.turn == O) {
            bully.play_best_move(game, 1000000);
            continue;
        }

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