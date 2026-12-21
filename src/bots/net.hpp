#pragma once
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
#include "core/uttt.hpp"

typedef float Floats __attribute__((vector_size(64), aligned(4), may_alias));

inline Floats& floats(float* p) { return *(Floats*)p; }
inline const Floats& floats(const float* p) { return *(const Floats*)p; }

struct Table {
    struct alignas(64) Line { float values[16]; };
    std::vector<Line> lines;
    void resize(size_t count) { lines.resize((count + 15) / 16); }
    float* data() { return lines[0].values; }
    const float* data() const { return lines[0].values; }
};

struct Layer {
    int in = 0;
    int out = 0;
    Table weights;
    Table bias;

};

struct Net {

    std::vector<Layer> layers;

    Layer moves;
    bool has_moves = false;
};

constexpr int MAX_WIDTH = 1024;
constexpr int STEP = 128;



[[noreturn]] inline void give_up(const char* why, const char* path) {
    throw std::runtime_error(std::string(why) + ": " + path);
}

inline Net load_net(const char* path) {
    std::unique_ptr<FILE, int (*)(FILE*)> closer(std::fopen(path, "rb"), std::fclose);
    FILE* file = closer.get();
    if (!file) give_up("can't open", path);

    auto read = [&](void* to, size_t bytes) {
        if (std::fread(to, 1, bytes, file) != bytes) give_up("file is too short", path);
    };

    auto read_layer = [&](Layer& layer, bool rows_per_input) {
        read(&layer.in, sizeof(int));
        read(&layer.out, sizeof(int));
        if (layer.in < 1 || layer.in > MAX_WIDTH || layer.out < 1 || layer.out > MAX_WIDTH)
            give_up("strange layer size", path);

        std::vector<float> rows(layer.in * layer.out);
        read(rows.data(), rows.size() * sizeof(float));

        layer.weights.resize(rows.size());
        for (int i = 0; i < layer.in; i++)
            for (int o = 0; o < layer.out; o++)
                layer.weights.data()[rows_per_input ? i * layer.out + o : o * layer.in + i] = rows[i * layer.out + o];

        layer.bias.resize(layer.out);
        read(layer.bias.data(), layer.out * sizeof(float));
    };

    int count = 0;
    read(&count, sizeof(int));
    if (count < 2 || count > 10) give_up("not a net", path);

    Net net;
    net.layers.resize(count);
    for (int l = 0; l < count; l++) read_layer(net.layers[l], l == 0);


    int next = std::fgetc(file);
    if (next != EOF) {

        std::ungetc(next, file);
        read_layer(net.moves, false);
        if (net.moves.in != net.layers[0].out || net.moves.out != 81) give_up("strange move part", path);
        net.has_moves = true;
    }

    if (net.layers[0].in != 198 || net.layers[0].out % STEP != 0) give_up("first layer must be 198 -> a multiple of 128", path);

    return net;
}


inline int find_facts(const Board& board, int* facts) {
    const uint16_t* me = board.game[board.turn];
    const uint16_t* them = board.game[board.turn ^ 1];
    int count = 0;

    auto add_mask = [&](int start, uint16_t mask) {
        while (mask) {
            facts[count++] = start + std::countr_zero(mask);
            mask &= mask - 1;
        }
    };

    uint16_t full = 0;
    for (int s = 0; s < 9; s++) {
        add_mask(s * 9, me[s]);
        add_mask(81 + s * 9, them[s]);
        if ((me[s] | them[s]) == 511) full |= 1 << s;
    }
    add_mask(162, me[9]);
    add_mask(171, them[9]);
    add_mask(180, full & ~(me[9] | them[9]));
    add_mask(189, board.subgame == 9 ? 511 : 1 << board.subgame);

    return count;
}

inline void first_layer(const Layer& layer, const Board& board, float* sums) {
    int facts[198];
    int count = find_facts(board, facts);

    for (int start = 0; start < layer.out; start += STEP) {
        const float* bias = layer.bias.data() + start;
        Floats a = floats(bias), b = floats(bias + 16), c = floats(bias + 32), d = floats(bias + 48);
        Floats e = floats(bias + 64), f = floats(bias + 80), g = floats(bias + 96), h = floats(bias + 112);

        for (int i = 0; i < count; i++) {
            const float* row = layer.weights.data() + facts[i] * layer.out + start;
            a += floats(row); b += floats(row + 16); c += floats(row + 32); d += floats(row + 48);
            e += floats(row + 64); f += floats(row + 80); g += floats(row + 96); h += floats(row + 112);
        }

        const Floats zero = {};
        float* to = sums + start;
        floats(to) = a > zero ? a : zero; floats(to + 16) = b > zero ? b : zero;
        floats(to + 32) = c > zero ? c : zero; floats(to + 48) = d > zero ? d : zero;
        floats(to + 64) = e > zero ? e : zero; floats(to + 80) = f > zero ? f : zero;
        floats(to + 96) = g > zero ? g : zero; floats(to + 112) = h > zero ? h : zero;
    }
}

inline float multiply_and_add(const float* x, const float* y, int count) {
    float total = 0;
    int i = 0;

    if (count >= STEP) {
        Floats a = {}, b = {}, c = {}, d = {}, e = {}, f = {}, g = {}, h = {};
        for (; i + STEP <= count; i += STEP) {
            a += floats(x + i) * floats(y + i); b += floats(x + i + 16) * floats(y + i + 16);
            c += floats(x + i + 32) * floats(y + i + 32); d += floats(x + i + 48) * floats(y + i + 48);
            e += floats(x + i + 64) * floats(y + i + 64); f += floats(x + i + 80) * floats(y + i + 80);
            g += floats(x + i + 96) * floats(y + i + 96); h += floats(x + i + 112) * floats(y + i + 112);
        }
        a += b + c + d + e + f + g + h;

        for (int k = 0; k < 16; k++) {
            total += a[k];
        }
    }

    for (; i < count; i++) {
        total += x[i] * y[i];
    }
    return total;
}

inline float evaluate(const Net& net, const Board& board) {
    float one[MAX_WIDTH], two[MAX_WIDTH];
    float* sums = one;
    float* next = two;


    first_layer(net.layers[0], board, sums);

    for (size_t l = 1; l < net.layers.size(); l++) {
        const Layer& layer = net.layers[l];
        bool is_last = l + 1 == net.layers.size();

        for (int o = 0; o < layer.out; o++) {
            const float* row = layer.weights.data() + o * layer.in;

            float sum = layer.bias.data()[o] + multiply_and_add(sums, row, layer.in);
            next[o] = is_last || sum > 0 ? sum : 0;
        }
        std::swap(sums, next);
    }

    return std::tanh(sums[0]);
}


inline void suggest(const Net& net, const Board& board, const Moves& moves, float* shares) {
    float sums[MAX_WIDTH];
    first_layer(net.layers[0], board, sums);

    float best = -1e9f;
    for (int i = 0; i < moves.count; i++) {
        int move = moves.list[i];
        const float* row = net.moves.weights.data() + move * net.moves.in;
        shares[i] = net.moves.bias.data()[move] + multiply_and_add(sums, row, net.moves.in);
        best = std::max(best, shares[i]);
    }

    float total = 0;
    for (int i = 0; i < moves.count; i++) {
        total += shares[i] = std::exp(shares[i] - best);
    }

    for (int i = 0; i < moves.count; i++) {
        shares[i] /= total;
    }
    
}



