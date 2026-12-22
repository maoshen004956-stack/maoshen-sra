// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <array>
#include <algorithm>
#include <cmath>
namespace jam::detail {

// Four damped, mutually coupled delays and a modulated stereo doubling tap.
// Fixed storage keeps effect changes allocation free.
struct Space {
    static constexpr int cap=16384, mask=cap-1;
    float line[4][cap]{}, dry[2][cap]{};
    int taps[4]{}, pos=0;
    float low[4]{}, phase=0, inc=0, base=0;
    float chorus=0, room=0;
    void reset() {
        for(auto& row:line) std::fill_n(row,cap,0.f);
        for(auto& row:dry) std::fill_n(row,cap,0.f);
        std::fill_n(low,4,0.f);
        pos=0;
    }
    void prepare(int rate) {
        inc=.39f/rate;
        base=.014f*rate;
        constexpr float seconds[]={.02973f,.03441f,.04173f,.05329f};
        for (int i=0;i<4;++i) taps[i]=int(seconds[i]*rate)|1;
        reset();
    }
    float tap(int side,float offset) {
        const int age=int(offset);
        const float a=dry[side][(pos-age)&mask], b=dry[side][(pos-age-1)&mask];
        return a+(b-a)*(offset-age);
    }
    void process(float& left, float& right) {
        dry[0][pos]=left;
        dry[1][pos]=right;
        phase+=inc;
        if(phase>=1.f) phase-=1.f;
        if (chorus>0) {
            const float lfo=.16f*std::sin(6.2831853f*phase);
            left+=chorus*.44f*tap(1,base*(1+lfo));
            right+=chorus*.44f*tap(0,base*(1-lfo));
        }
        float total=0.f;
        for (int i=0;i<4;++i) {
            const float y=line[i][(pos-taps[i])&mask];
            low[i]+=.49f*(y-low[i]);
            if (std::abs(low[i])<1.e-18f) low[i]=0;
            total+=low[i];
        }
        for(int i=0;i<4;++i)
            line[i][pos]=.35f*(i%2?right:left)+.76f*(.5f*total-low[i]);
        left+=room*(low[0]-low[3]);
        right+=room*(low[1]-low[2]);
        pos=(pos+1)&mask;
    }
};
}
