// SPDX-License-Identifier: AGPL-3.0-only
#include "StudioRack.h"
#include "DrumMap.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>

using namespace jam;
int main(int argc,char** argv) {
    assert(argc==2);
    assert(drumKey(127,73,13,false)==42 && drumKey(127,76,21,false)==44);
    assert(drumKey(127,69,13,false)==36 && drumKey(126,43,13,false)==64);
    assert(drumKey(127,76,27,true)==38 && drumKey(0,0,27,true)==27);
    assert(drumKey(126,0,12,false)==12 && drumKey(0,0,44,true)==44);
    StudioRack r;
    assert(!r.load("/missing/maojam-studio",48000));
    assert(r.load(argv[1],48000));
    float levels[16];
    std::fill_n(levels,16,1.f);
    for(int rate:{44100,48000}) {
        r.prepare(rate);
        for(auto note:std::vector<std::array<int,3>>{{9,0,36},{9,0,38},{9,0,42},
                {9,0,46},{4,0,60},{5,27,52},{1,33,36},{5,26,55},{6,24,59},{7,29,61},{2,30,62}}) {
            auto [ch,pc,key]=note;
            float previous=0;
            for(int repeat=0;repeat<3;++repeat) {
                int route=r.start(ch,0,pc,key,90,64,0,0);
                assert(route>=128);
                if(ch==4)assert(!r.start(5,0,0,key,90,64,0,0));
                double energy=0;
                for(int i=0;i<160;++i) {
                    float data[128]{};
                    if(i==105)r.end(route);
                    r.render(data,64,levels);
                    for(float v:data)energy+=double(v)*v;
                }
                assert(std::isfinite(energy)&&energy>.00001);
                if(ch==9 && repeat)assert(std::abs(energy-previous)>.00001);
                previous=float(energy);
                r.control(ch,120,0);
            }
        }
        assert(!r.start(9,0,0,75,100,64,0,0));
        assert(!r.start(5,0,28,60,100,64,0,0));
        r.mask=0;
        assert(!r.start(9,0,0,36,100,64,0,0));
        // All combinations including switches during a held note.
        for(int mask=0;mask<=studioParts::all;++mask){
            r.mask=mask;
            int part=0;
            for(auto n:std::vector<std::array<int,3>>{{9,0,36},{4,0,60},{5,27,52},{1,33,36},{5,26,55},{6,24,59},{7,29,61},{2,30,62}}){
                auto [ch,pc,key]=n;
                int route=r.start(ch,0,pc,key,96,64,0,0);
                assert((route!=0)==bool(mask&(1<<part)));
                if(route){
                    assert(route/128==part+1);
                    r.mask=0;
                    r.end(route);
                    r.control(ch,120,0);
                    r.mask=mask;
                }
                ++part;
            }
            assert(!r.start(0,0,0,60,100,64,0,0));
        }
        r.mask=studioParts::all;
    }
    std::puts("PASS: Studio routing, alternate hits, releases, fallback, 44.1/48 kHz");
}
