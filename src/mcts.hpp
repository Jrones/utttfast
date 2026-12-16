#pragma once
#include <cstdint>


struct Node {
    int parent;
    int first_child;
    int visits;
    int score;
    uint8_t child_count;
    uint8_t move;

};