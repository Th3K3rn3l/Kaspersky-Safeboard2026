#pragma once
#include <vector>
#include <string>
#include <queue>

struct Node {
    Node* next[256];
    Node* fail;
    std::vector<int> pattern_indices;

    Node() {
        for (int i = 0; i < 256; i++) next[i] = nullptr;
        fail = nullptr;
    }
};

class AhoCorasick {
public:
    AhoCorasick();

    void add_pattern(const std::string& pattern, int id);
    void build();
    Node* get_root();

private:
    Node* root;
};