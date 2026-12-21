#include <algorithm>
#include <chrono>
#include <string>
#include "bots/net.hpp"
#include "training/sample.hpp"



template <typename T>
void read(FILE* file, T* to, size_t count) {
    if (std::fread(to, sizeof(T), count, file) != count) {
        std::printf("test file is too short\n");
        std::exit(1);
    }
}

int main(int argc, char** argv) {
    std::string name = argc > 1 ? argv[1] : "moves1";
    std::string path = "data/nets/" + name;

    const Net net = load_net((path + ".bin").c_str());
    for (const Layer& layer : net.layers)
        std::printf("%d -> %d\n", layer.in, layer.out);
    if (!net.has_moves) {
        std::printf("this net has no move part\n");
        return 1;
    }
    std::printf("moves: %d -> %d\n", net.moves.in, net.moves.out);



    std::vector<Sample> samples(1000);
    std::vector<float> answers(1000 * 82);

    FILE* boards_file = std::fopen((path + ".boards").c_str(), "rb");
    FILE* answers_file = std::fopen((path + ".answers").c_str(), "rb");
    if (!boards_file || !answers_file) {
        std::printf("can't open the test files\n");
        return 1;
    }
    read(boards_file, samples.data(), samples.size());
    read(answers_file, answers.data(), answers.size());
    std::fclose(boards_file);
    std::fclose(answers_file);

    std::vector<Board> boards;
    for (const Sample& sample : samples) {
        Board board;
        std::copy(&sample.game[0][0], &sample.game[0][0] + 20, &board.game[0][0]);
        board.subgame = sample.subgame;
        board.turn = sample.turn;
        boards.push_back(board);
    }

    // same answers?
    float worst_value = 0, worst_share = 0;
    for (int i = 0; i < 1000; i++) {
        const float* wanted = &answers[i * 82];
        worst_value = std::max(worst_value, std::abs(evaluate(net, boards[i]) - wanted[0]));

        Moves moves = boards[i].legal_moves();
        float shares[81], all[81] = {};
        suggest(net, boards[i], moves, shares);
        for (int m = 0; m < moves.count; m++) all[moves.list[m]] = shares[m];
        for (int m = 0; m < 81; m++) worst_share = std::max(worst_share, std::abs(all[m] - wanted[1 + m]));
    }
    std::printf("biggest difference: value %.7f, moves %.7f   %s\n", worst_value, worst_share, worst_value < 0.0001f && worst_share < 0.0001f ? "OK" : "WRONG");



    auto time = [&](const char* what, auto ask) {
        auto began = std::chrono::steady_clock::now();
        float sum = 0;
        for (int round = 0; round < 100; round++)
            for (const Board& board : boards) sum += ask(board);
        double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
        std::printf("%s: %.0f boards per second on one thread  (ignore this: %f)\n", what, 100000 / seconds, sum);
    };
    time("value", [&](const Board& board) { return evaluate(net, board); });
    time("moves", [&](Board board) {
        float shares[81];
        suggest(net, board, board.legal_moves(), shares);
        return shares[0];
    });
}



