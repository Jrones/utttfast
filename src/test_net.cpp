#include <algorithm>
#include <chrono>
#include <string>
#include "net.hpp"
#include "training/sample.hpp"

template <typename T>
void read(FILE* file, T* to, size_t count) {
    if (std::fread(to, sizeof(T), count, file) != count) {
        std::printf("test file is too short\n");
        std::exit(1);
    }
}

int main(int argc, char** argv) {
    std::string name = argc > 1 ? argv[1] : "net_512_32";
    std::string folder = "training/nets/";

    const Net net = load_net((folder + name + ".bin").c_str());
    for (const Layer& layer : net) {
        std::printf("%d -> %d\n", layer.in, layer.out);
    }

    std::vector<Sample> samples(1000);
    std::vector<float> answers(1000);

    FILE* boards_file = std::fopen((folder + "test_boards.bin").c_str(), "rb");
    FILE* answers_file = std::fopen((folder + name + ".answers").c_str(), "rb");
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

    // diff same as before=?
    float worst = 0;
    for (int i = 0; i < 1000; i++) {
        float mine = evaluate(net, boards[i]);
        worst = std::max(worst, std::abs(mine - answers[i]));
        if (i < 5) std::printf("C++ %+.5f   PyTorch %+.5f\n", mine, answers[i]);
    }
    std::printf("biggest difference: %.7f  %s\n", worst, worst < 0.0001f ? "OK" : "WRONG");

    //perf
    auto began = std::chrono::steady_clock::now();
    float sum = 0;
    for (int round = 0; round < 100; round++)
        for (const Board& board : boards) sum += evaluate(net, board);
    double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
    std::printf("%.0f boards per second on one thread  (ignore: %f)\n", 100000 / seconds, sum);
}