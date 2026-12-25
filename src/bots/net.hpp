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
#include <immintrin.h>
#include "core/uttt.hpp"

typedef float Floats __attribute__((vector_size(64), aligned(4), may_alias));

inline Floats& floats(float* p) { return *(Floats*)p; }
inline const Floats& floats(const float* p) { return *(const Floats*)p; }

#ifdef __AVX512F__
constexpr int LANES = 16;
#else
constexpr int LANES = 8;
#endif
typedef float Lane __attribute__((vector_size(LANES * 4), aligned(4), may_alias));
inline Lane& lane(float* p) { return *(Lane*)p; }
inline const Lane& lane(const float* p) { return *(const Lane*)p; }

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
    int stride = 0;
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

        layer.stride = rows_per_input ? (layer.out + 15) / 16 * 16 : 0;
        layer.weights.resize(rows_per_input ? layer.in * layer.stride : rows.size());
        for (int i = 0; i < layer.in; i++)
            for (int o = 0; o < layer.out; o++)
                layer.weights.data()[rows_per_input ? i * layer.stride + o : o * layer.in + i] = rows[i * layer.out + o];

        layer.bias.resize(layer.out);
        read(layer.bias.data(), layer.out * sizeof(float));
    };

    int count = 0;
    read(&count, sizeof(int));
    if (count < 2 || count > 10) give_up("not a net", path);

    Net net;
    net.layers.resize(count);
    for (int l = 0; l < count; l++) {
        read_layer(net.layers[l], l <= 1);
    }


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


constexpr int CHUNK = 8 * LANES;

inline void first_layer(const Layer& layer, const Board& board, float* sums) {

    int facts[198];
    int count = find_facts(board, facts);


    for (int start = 0; start < layer.out; start += CHUNK) {
        Lane part[8];

        for (int p = 0; p < 8; p++) { 
            part[p] = lane(layer.bias.data() + start + p * LANES); 
        }

        for (int i = 0; i < count; i++) {
            const float* row = layer.weights.data() + facts[i] * layer.out + start;
            for (int p = 0; p < 8; p++) { 
                part[p] += lane(row + p * LANES); 
            }
        }

        const Lane zero = {};
        for (int p = 0; p < 8; p++) { 
            lane(sums + start + p * LANES) = part[p] > zero ? part[p] : zero; 
        }
    }
}

inline float multiply_and_add(const float* x, const float* y, int count) {
    float total = 0;
    int i = 0;

    if (count >= CHUNK) {
        Lane part[8] = {};
        for (; i + CHUNK <= count; i += CHUNK) {
            for (int p = 0; p < 8; p++) { 

                part[p] += lane(x + i + p * LANES) * lane(y + i + p * LANES); 
            }
        }
        for (int p = 1; p < 8; p++) { 
            part[0] += part[p];
        }
        for (int k = 0; k < LANES; k++) { 
            total += part[0][k];
        }
    }

    for (; i < count; i++) {
        total += x[i] * y[i];
    }



    return total;
}



struct NonzeroTable {
    alignas(32) int32_t spots[256][8];
    NonzeroTable() {
        for (int mask = 0; mask < 256; mask++) {
            int n = 0;
            for (int bit = 0; bit < 8; bit++) {
                spots[mask][bit] = 0;
                if (mask & (1 << bit)) { spots[mask][n++] = bit; }
            }
        }
    }
};


inline const NonzeroTable nonzero_table;


inline int find_nonzero(const float* sums, int count, int* on) {
    int found = 0;
    const __m256 zero = _mm256_setzero_ps();
    for (int start = 0; start < count; start += 8) {
        unsigned mask = _mm256_movemask_ps(_mm256_cmp_ps(_mm256_loadu_ps(sums + start), zero, _CMP_NEQ_OQ));
        __m256i spots = _mm256_load_si256((const __m256i*)nonzero_table.spots[mask]);
        _mm256_storeu_si256((__m256i*)(on + found), _mm256_add_epi32(spots, _mm256_set1_epi32(start)));
        found += std::popcount(mask);

        
    }
    return found;
}

inline void sparse_layer(const Layer& layer, const float* sums, float* next, bool is_last) {
    int on[MAX_WIDTH + 8];
    int found = find_nonzero(sums, layer.in, on);

    alignas(64) float total[MAX_WIDTH];
    for (int o = 0; o < layer.stride; o += 16) {
        floats(total + o) = floats(layer.bias.data() + o);
    }

    const float* weights = layer.weights.data();
    if (layer.stride == 32) {
        constexpr int PARTS = 32 / LANES;
        constexpr int ROWS = 8 / PARTS;
        Lane part[ROWS][PARTS] = {};
        for (int p = 0; p < PARTS; p++) { part[0][p] = lane(total + p * LANES); }

        int i = 0;
        for (; i + ROWS <= found; i += ROWS) {
            for (int r = 0; r < ROWS; r++) {
                const float* row = weights + on[i + r] * 32;
                float value = sums[on[i + r]];
                for (int p = 0; p < PARTS; p++) { part[r][p] += value * lane(row + p * LANES); }
            }
        }
        for (; i < found; i++) {
            const float* row = weights + on[i] * 32;
            float value = sums[on[i]];
            for (int p = 0; p < PARTS; p++) { part[0][p] += value * lane(row + p * LANES); }
        }

        for (int p = 0; p < PARTS; p++) {
            Lane all = part[0][p];
            for (int r = 1; r < ROWS; r++) { all += part[r][p]; }
            lane(total + p * LANES) = all;
        }
    } else {
        for (int i = 0; i < found; i++) {
            const float* row = weights + on[i] * layer.stride;
            float value = sums[on[i]];
            for (int o = 0; o < layer.stride; o += 16) {
                floats(total + o) += value * floats(row + o);
            }
        }
    }

    for (int o = 0; o < layer.out; o++) {
        next[o] = is_last || total[o] > 0 ? total[o] : 0;
    }
}

inline float evaluate(const Net& net, const Board& board) {
    float one[MAX_WIDTH], two[MAX_WIDTH];
    float* sums = one;
    float* next = two;


    first_layer(net.layers[0], board, sums);

    sparse_layer(net.layers[1], sums, next, net.layers.size() == 2);
    std::swap(sums, next);

    for (size_t l = 2; l < net.layers.size(); l++) {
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



