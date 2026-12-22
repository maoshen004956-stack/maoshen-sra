// SPDX-License-Identifier: AGPL-3.0-only
// Quick compatibility check for an optional, local SRA collection.
// Reads the originals in place. Never copies them into a distribution.
#include "Engine.h"
#include <cmath>
#include <fstream>
#include <iostream>
#include <vector>

static std::vector<char> read(const char* name) {
    std::ifstream in(name, std::ios::binary | std::ios::ate);
    auto n = in.tellg();
    if (n <= 0 || n > 160*1024*1024) return {};
    std::vector<char> bytes(static_cast<std::size_t>(n));
    in.seekg(0);
    if (!in.read(bytes.data(), n)) return {};
    return bytes;
}

int main(int argc, char** argv) {
    if (argc < 3) return 2;
    jam::Engine e;
    auto font = read(argv[1]);
    if (!e.loadFont(font.data(), font.size())) return 3;
    e.prepare(48000);
    int loaded = 0, sounded = 0;
    for (int index = 2; index < argc; ++index) {
        const auto data = read(argv[index]);
        e.panic();
        if (!e.loadStyle(data.data(), data.size())) {
            std::cerr << "Unsupported: " << argv[index] << '\n';
            continue;
        }
        ++loaded;
        e.chord(0, 0);
        e.command(0);
        float l[480], r[480], peak = 0;
        for (int j = 0; j < 200; ++j) {
            e.render(l, r, 480);
            for (int k = 0; k < 480; ++k) {
                if (!std::isfinite(l[k]) || !std::isfinite(r[k])) return 4;
                peak = std::max(peak, std::max(std::abs(l[k]), std::abs(r[k])));
            }
        }
        if (peak > 0.0001f) ++sounded;
        else std::cerr << "Silent opening: " << argv[index] << '\n';
    }
    std::cout << "Files " << argc-2 << ", loaded " << loaded
              << ", audible in first two seconds " << sounded << '\n';
    return loaded == argc-2 && sounded == loaded ? 0 : 1;
}
