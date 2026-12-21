#!/bin/sh
cd "$(dirname "$0")/.." || exit 1
mkdir -p bin
g++ -std=c++23 -O3 -march=native -Wall -Wextra -Isrc src/tools/main.cpp -o bin/play && bin/play "$@"
