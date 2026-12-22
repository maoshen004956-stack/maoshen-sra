// SPDX-License-Identifier: AGPL-3.0-only
#include "Engine.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
#include <unistd.h>

static std::vector<char> readBytes(const std::string& path) {
    std::ifstream in(path,std::ios::binary);
    return {std::istreambuf_iterator<char>(in),{}};
}

// Exercise the app's asynchronous swap order: prepare the new engine while
// retaining the current one. stdout is optionally a stereo float A/B preview.
int main(int argc,char** argv) {
    bool audio=argc==2 && std::string(argv[1])=="--audio" && !isatty(fileno(stdout));
    const std::string original="GeneralUser-GS.sf3", fluid="FluidR3 GM.sf2";
    std::unique_ptr<jam::Engine> active;
    const auto style=readBytes("Resources/Styles/01 Velvet Pop.mid");
    std::vector<float> first;
    int pass=0;
    for (const auto& name:{original,fluid,fluid,original}) {
        auto next=std::make_unique<jam::Engine>();
        const auto data=readBytes("Resources/Sounds/"+name);
        if (!next->loadFont(data.data(),data.size(),"builtin:"+name) ||
            !next->loadStyle(style.data(),style.size())) return 1;
        active=std::move(next);
        active->prepare(48000);
        active->tempo(100);
        active->chord(0,3);
        active->command(SRA_CMD_START);
        std::vector<float> clip;
        float peak=0;
        for (int t=0;t<960;++t) {
            if (t==240) active->chord(9,11);
            if (t==480) active->chord(2,11);
            if (t==720) active->chord(7,2);
            float left[480],right[480];
            active->render(left,right,480);
            for(int i=0;i<480;++i) for(float sample:{left[i],right[i]}) {
                if(!std::isfinite(sample)) return 2;
                peak=std::max(peak,std::abs(sample));
                clip.push_back(sample*std::min(1.f,((960-t)*480-i)/7200.f));
            }
        }
        if (peak<.001f) return 3;
        if (pass==0) first=clip;
        else if ((first==clip)!=(name==original)) return 4;
        if (audio && pass<2) std::fwrite(clip.data(),sizeof(float),clip.size(),stdout);
        std::fprintf(stderr,"%s peak %.3f OK\n",name.c_str(),peak);
        ++pass;
    }
}
