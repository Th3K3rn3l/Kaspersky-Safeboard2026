#include "aho_corasick.h"

AhoCorasick::AhoCorasick() : root(new Node()) {}

void AhoCorasick::add_pattern(const std::string& pattern, int id) {
    Node* curr = root;
    for (unsigned char c : pattern) {
        if (!curr->next[c]) curr->next[c] = new Node();
        curr = curr->next[c];
    }
    curr->pattern_indices.push_back(id);
}

void AhoCorasick::build() {
    std::queue<Node*> q;
    for (int i = 0; i < 256; i++) {
        if (root->next[i]) {
            root->next[i]->fail = root;
            q.push(root->next[i]);
        } else {
            root->next[i] = root;
        }
    }

    while (!q.empty()) {
        Node* u = q.front();
        q.pop();

        for (int i = 0; i < 256; i++) {
            if (u->next[i]) {
                u->next[i]->fail = u->fail->next[i];

                auto& f_ids = u->next[i]->fail->pattern_indices;
                u->next[i]->pattern_indices.insert(
                    u->next[i]->pattern_indices.end(),
                    f_ids.begin(), f_ids.end()
                );

                q.push(u->next[i]);
            } else {
                u->next[i] = u->fail->next[i];
            }
        }
    }
}

Node* AhoCorasick::get_root() {
    return root;
}