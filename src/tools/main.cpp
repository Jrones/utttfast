// play against the bot in the terminal
// play.exe [net] [looks] [x or o]      for example: .\run\play.bat moves2 100000 o

#include <cstdlib>
#include <exception>
#include <iostream>
#include <print>
#include <string>
#include "bots/mcts_net.hpp"
#include "core/uttt.hpp"

int main(int argc, char **argv) {
    std::string name = argc > 1 ? argv[1] : "moves2";
    int looks = argc > 2 ? std::atoi(argv[2]) : 100000;
    int me = argc > 3 && (argv[3][0] == 'o' || argv[3][0] == 'O') ? O : X ;

    Net net;
    try {
        net = load_net(("data/nets/" + name + ".bin").c_str());
    } catch (const std::exception &error) {
        std::println("{}", error.what());
        return 1;
    }

    MctsNet bot(net, 4, sizeof(NodeNet));
    bot.grows = true;
    if (looks < 1) looks = 1;

    std::println("{} with {} looks per move. you are {}", name, looks, me == X ? 'X' : 'O');
    Board game;

    while (!game.ended()) {
        game.show_board();

        if (game.turn != me) {
            int move = bot.best_move(game, looks);
            const NodeNet &root = bot.nodes[bot.root];
            double eval = -root.score() / root.visits();

            game.play(move / 9, move % 9);
            std::print("bot played subgame {} cell {}   it thinks: {:+.2f}", move / 9 + 1, move % 9 + 1, eval);
            if (root.proven == -1) std::print("   (it has a forced win)");
            if (root.proven == 1) std::print("   (you have a forced win!)");
            std::println("");
            continue;
        }

        int n;
        std::print("{} pick {} 1-9: ", game.turn == X ? 'X' : 'O', game.subgame == 9 ? "subgame" : "cell");
        if (!(std::cin >> n)) return 0;
        if (!game.press(n - 1)) std::println("nope");
    }

    game.show_board();
    if (game.won_big_game()) std::println("{} won the game.", game.turn == O ? 'X' : 'O');
    else std::println("Draw.");
}





