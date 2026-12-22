// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "Engine.h"
#include <algorithm>
#include <array>
#include <cstdint>

namespace jam::detail {
struct Chord {
    int root=-1, type=0, bass=-1;
    explicit operator bool() const { return root>=0; }
};

// Capture overlapping notes across MIDI channels. Releases may resolve
// a legato transition, but must not turn a held seventh into a triad.
struct LeftHand {
    std::array<unsigned,128> down{};
    Chord pending;
    int remaining=0;

    Chord recognize() const {
        int pc[6], count=0, low=-1;
        unsigned mask=0;
        for (int k=0;k<128;k++) if (down[k] && !(mask & (1u<<(k%12)))) {
            if (count==6) return {};
            if (low<0) low=k;
            mask |= 1u<<(k%12);
            pc[count++]=k%12;
        }
        if (count==2 && low+12<128 && down[low+7] && down[low+12])
            return {pc[0],CHORD_XSUS,pc[0]};
        if (count<3) return {};
        // Pitch-class sets, indexed with native ChordTypeId.
        constexpr const char* shapes[]={"047","0479","047a","047b","0247a","0247","0247b",
            "057","057a","037","0379","037a","0237a","0237","0357","0357a",
            "048","036","0369","036a","","07a","0147a","0347a","0479a","0467a","0478a"};
        static_assert(sizeof(shapes)/sizeof(*shapes)==CHORD_COUNT);
        for (int i=0;i<count;i++) {
            const int root=pc[i];
            const unsigned value=((mask|(mask<<12))>>root)&4095;
            for (int type=0;type<CHORD_COUNT;++type) {
                unsigned pattern=0;
                for (auto s=shapes[type];*s;++s)
                    pattern|=1u<<(*s>='a'?*s-'a'+10:*s-'0');
                if (type>=CHORD_X7B9) {
                    // Jazz shells often omit the fifth. The thirteenth
                    // can additionally include the ninth.
                    const auto shell=type==CHORD_X13 ? value & ~(1u<<2) : value;
                    if ((shell|(1u<<7))==pattern) return {root,type,pc[0]};
                } else if (value==pattern) return {root,type,pc[0]};
            }
        }
        return {};
    }
    void note(int ch, int key, bool pressed, int rate) {
        if (pressed) {
            down[key]|=1u<<ch;
            pending=recognize();
            remaining=rate*30/1000;
        } else {
            down[key]&=~(1u<<ch);
            if (remaining>0 && !pending) pending=recognize();
        }
    }
};

// One MIDI-clock pulse = 1/24 of a quarter note. All storage is reserved
// ahead of the audio callback. Events are appended in transport order.
class Recorder {
    struct Event { int pulse; Chord chord; };
    std::array<Event, 8192> events;
    int size=0, read=0, pos=0, perBar=96, bars=0, mode=0;
    bool finishing=false;
    int length() const { return perBar*bars; }
public:
    void reset() { mode=size=read=pos=bars=0; finishing=false; }
    void arm(int count, int pulses) {
        reset();
        mode=1;
        bars=std::max(count,0);
        perBar=std::clamp(pulses,1,864);
    }
    LoopInfo info() const {
        const int t=std::max(0,pos);
        return {mode,bars,mode?1+t/perBar:0,
            bars?float(t)/float(length()):float(t%perBar)/float(perBar)};
    }
    bool input(Chord c, std::int64_t clock) {
        if (!mode) return true;
        if (mode==3 || finishing) return false;
        if (mode==1 && !size) {
            pos=int(clock%perBar);
            if (pos>2) pos-=perBar;
            if (pos>=0) mode=2;
        }
        const int tick=std::max(0,(pos+2)/4*4);
        if (!bars || tick<length()) {
            if (size && events[size-1].pulse==tick) events[size-1].chord=c;
            else if (size<int(events.size())) events[size++]={tick,c};
            else if (!bars) { bars=1+pos/perBar; finishing=true; }
        }
        return true;
    }
    Chord finish() {
        if (mode!=2 || bars) return {};
        int within=pos%perBar;
        if (pos>=perBar && within<=3) {
            bars=pos/perBar;
            pos=within;
            read=1;
            mode=3;
            return events[0].chord;
        }
        bars=1+pos/perBar;
        finishing=true;
        return pos>=length()-1?events[0].chord:Chord{};
    }
    Chord tick() {
        if (!mode || !size) return {};
        if (++pos==0) mode=2;
        if (!bars && pos>=4095*perBar) { bars=4096; finishing=true; }
        if (bars && pos==length()) { pos=0; read=1; mode=3; }
        // SRA applies chord changes on its next grid. Prime that grid
        // one clock early, including the transition back to bar one.
        if (bars && pos==length()-1) return events[0].chord;
        if (mode==3 && read<size && events[read].pulse<=pos+1) return events[read++].chord;
        return {};
    }
};
} // namespace jam::detail
