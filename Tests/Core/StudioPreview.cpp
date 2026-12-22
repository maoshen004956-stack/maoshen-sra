// SPDX-License-Identifier: AGPL-3.0-only
// Render identical 12-bar performances as 48 kHz interleaved stereo floats.
#include <fstream>
#include <vector>
#include <iostream>
#include <cmath>
#include "Engine.h"
using namespace jam;
std::vector<char> readFile(const char* path) {
    std::ifstream f(path,std::ios::binary);
    return std::vector<char>((std::istreambuf_iterator<char>(f)),{});
}
int main(int argc,char**argv) {
    if(argc!=4)return 4;
    auto font=readFile(argv[1]),style=readFile(argv[2]);
    for(int pro=0;pro<=1;pro++){
        Engine engine;
        if(!engine.loadFont(font.data(),font.size(),"local-test") || !engine.loadStyle(style.data(),style.size()))return 1;
        if(pro&&!engine.loadStudio(argv[3]))return 2;
        engine.prepare(48000);
        float gain[]={.78f,.86f,.88f,.83f,.94f};
        for(int i=0;i<5;++i)engine.mix(i,gain[i]);
        engine.effects(.15f,.07f);
        engine.tempo(100);
        int roots[]={0,5,0,0,5,5,0,0,7,5,0,7};
        std::ofstream out(pro?"studio.raw":"standard.raw",std::ios::binary);
        for(int bar=0;bar<=12;bar++){
            if(bar==12)engine.command(SRA_CMD_STOP);
            else engine.chord(roots[bar],2);
            if(!bar)engine.command(SRA_CMD_START);
            if(bar==4)engine.command(SRA_CMD_MAIN_B);
            if(bar==8)engine.command(SRA_CMD_MAIN_C);
            for(int frame=0;frame<(bar==12?48000:115200);frame+=480){
                float a[480],b[480],stereo[960];
                engine.render(a,b,480);
                for(int i=0;i<480;i++){
                    stereo[i*2]=a[i];stereo[i*2+1]=b[i];
                    if(!std::isfinite(a[i]+b[i]))return 3;
                }
                out.write((char*)stereo,sizeof stereo);
            }
        }
        engine.panic();
    }
}
