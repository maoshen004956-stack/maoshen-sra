// SPDX-License-Identifier: AGPL-3.0-only
// Print interleaved 48 kHz stereo float samples to stdout for the release demo.
#include "Engine.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>
#include <unistd.h>

static std::vector<char> bytes(const char* f) {
    std::ifstream file(f, std::ios::binary);
    return std::vector<char>(std::istreambuf_iterator<char>(file), {});
}
int main() {
    if (isatty(fileno(stdout))) return 2;
    jam::Engine player;
    auto bank = bytes("Resources/Sounds/GeneralUser-GS.sf3");
    if (!player.loadFont(bank.data(),bank.size())) return 1;
    player.prepare(48000);
    player.effects(0.15f, 0.07f);
    const char* styles[] = {"Resources/Styles/01 Velvet Pop.mid",
                            "Resources/Styles/03 Coral Bossa.mid",
                            "Resources/Styles/04 Pocket Funk.mid"};
    const int beats[] = {96, 120, 108};
    const int roots[] = {0,9,2,7,0,5,2,7,0};
    const int kinds[] = {3,11,11,2,6,3,12,24,3};
    for (int s=0; s<3; ++s) {
        player.panic();
        auto part = bytes(styles[s]);
        if (!player.loadStyle(part.data(),part.size())) return 1;
        player.tempo(beats[s]);
        const double bar = 48000.0*240.0/beats[s];
        int pos = 0;
        for (int i=0; i<9; ++i) {
            player.chord(roots[i],kinds[i]);
            if (i==0) player.command(SRA_CMD_START);
            if (i==3) player.command(SRA_CMD_FILL_B);
            const int end = static_cast<int>(std::round((i+1)*bar));
            while (pos<end) {
                int n = std::min(480,end-pos);
                float l[480],r[480],stereo[960];
                player.render(l,r,n);
                for (int j=0; j<n; ++j,++pos) {
                    float fade = i==8 ? std::min(1.f, (end-pos)/48000.f) : 1.f;
                    stereo[2*j] = l[j]*fade;
                    stereo[2*j+1] = r[j]*fade;
                }
                if (std::fwrite(stereo,2*sizeof(float),n,stdout) != (size_t)n) return 1;
            }
        }
    }
}
