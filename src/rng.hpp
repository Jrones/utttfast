#pragma once

#include <cstdint>
#include <random>

struct Rng {
    uint64_t state;

    Rng() : Rng((uint64_t(std::random_device{}()) << 32) | std::random_device{}()) {}
    explicit Rng(uint64_t seed) : state(seed ? seed : 1) {}

    uint32_t next() {
        state ^= state << 13;
        state ^= state >> 7;
        state ^= state << 17;
        return state >> 32;
    }

    uint32_t below(uint32_t n) {
        return (uint64_t(next()) * n) >> 32;
    }
};

inline Rng rng;