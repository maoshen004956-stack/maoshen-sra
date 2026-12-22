// SPDX-License-Identifier: AGPL-3.0-only
#include "Engine.h"
#include <fstream>
#include <iostream>
#include <vector>
#include <iterator>
#include <string>

int main() {
    jam::Engine engine;
    std::string path;
    while (std::getline(std::cin, path)) {
        std::ifstream file(path, std::ios::binary);
        std::vector<char> data(std::istreambuf_iterator<char>(file), {});
        if (!engine.loadStyle(data.data(),data.size())) {
            std::cerr << "Unsupported style: " << path << '\n';
            return 1;
        }
        const auto s = engine.status();
        std::cout << s.tempo << " " << s.beats_per_bar << " " << s.note_value << '\n';
    }
}
