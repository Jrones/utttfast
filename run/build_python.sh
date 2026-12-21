#!/bin/sh
cd "$(dirname "$0")/.." || exit 1
mkdir -p bin
g++ -std=c++23 -O3 -march=native -Wall -Wextra -Isrc -shared -fPIC src/python/ut3_c.cpp -o bin/ut3_bot.so && echo "built bin/ut3_bot.so"
