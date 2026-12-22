// SPDX-License-Identifier: AGPL-3.0-only
#include "Engine.h"
#include "Performance.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

using jam::Engine;
using Bytes = std::vector<char>;
static Bytes read(const char* path) {
    std::ifstream source(path, std::ios::binary);
    assert(source);
    return {std::istreambuf_iterator<char>(source),{}};
}
static float peak(Engine& e, int frames) {
    float top=0;
    float a[217],b[217];
    while(frames>0) {
        const int n=std::min(frames,217);
        e.render(a,b,n);
        for(int i=0;i<n;++i) {
            assert(std::isfinite(a[i]) && std::isfinite(b[i]));
            top=std::max({top,std::abs(a[i]),std::abs(b[i])});
        }
        frames-=n;
    }
    return top;
}
struct Trace {
    int pulse=0, drum=0, bass=0, acc=0, key=0, lastSoloRelease=-1;
    int pitchMask=0;
    bool held[16][128]{};
    int playing(int channel) const {
        return int(std::count(held[channel],held[channel]+128,true));
    }
    int backing() const {
        int n=0;
        for (int ch=1;ch<16;++ch) if (ch!=8 && ch!=9) n+=playing(ch);
        return n;
    }
    static void send(void* ctx, int status, int a, int b) {
        auto& t=*static_cast<Trace*>(ctx);
        auto* notes=t.held[status&15];
        if ((status&240)==0xb0 && (a==120 || a==123)) std::fill_n(notes,128,false);
        if ((status&240)==0x80 || ((status&240)==0x90 && !b)) notes[a]=false;
        if(status==0xf8) ++t.pulse;
        if(status==0x80) t.lastSoloRelease=a;
        if ((status&0xf0)==0x90 && b) {
            assert(!notes[a]);
            notes[a]=true;
            if(status==0x99 || status==0x98) t.drum++;
            else if(status==0x91) t.bass++;
            else if(status==0x90) t.key++;
            else { t.acc++; t.pitchMask|=1<<(a%12); }
        }
    }
    void to(Engine& e, int target) {
        for (int n=0;n<100000 && pulse<target;++n) e.render(nullptr,nullptr,128);
        assert(pulse==target);
    }
};
static std::string name(const Engine& e) { return e.status().chord_name; }

static void bankLifecycle(const Bytes& sf,Engine& e) {
    auto first=std::make_unique<Engine>();
    assert(first->loadFont(sf.data(),sf.size()));
    first->patch(33);
    first->solo(54,98);
    assert(e.loadFont(sf.data(),sf.size()));
    assert(e.status().melody_patch==0 && peak(e,512)==0);
    assert(peak(*first,12000)>.0001f);
    first.reset();
    // Create, render, and retire independent players on two loader threads
    // while the original continues playing on its own render thread.
    auto load=[&] {
        for (int n=0;n<5;++n) {
            Engine other;
            assert(other.loadFont(sf.data(),sf.size()));
            other.prepare(44100);
            assert(peak(other,100)==0);
            other.solo(59+n,100);
            assert(peak(other,5000)>.0001f);
        }
    };
    std::thread a(load),b(load);
    e.solo(60,96);
    assert(peak(e,96000)>.0001f);
    a.join();
    b.join();
    e.panic();
    assert(!e.loadFont(sf.data(),sf.size()-1));
    auto damaged=sf;
    constexpr char marker[]="phdr";
    auto it=std::find_end(damaged.begin(),damaged.end(),marker,marker+4);
    assert(it!=damaged.end() && damaged.end()-it>=34);
    it[32]=it[33]=char(0xff); // Invalid first preset's zone index.
    assert(!e.loadFont(damaged.data(),damaged.size()));
}

static void releaseAndSwitch(Engine& e,const Bytes& style) {
    Trace t;
    e.setMidiOut(Trace::send,&t);
    e.chord(0,CHORD_XMAJ7);
    e.command(SRA_CMD_START);
    t.to(e,10);
    assert(t.backing()>0);
    e.solo(80,100);
    e.command(SRA_CMD_TOGGLE_ACC);
    e.command(SRA_CMD_TOGGLE_ACCBASS);
    assert(!t.backing() && t.playing(0));
    t.to(e,110);
    assert(!t.backing());
    e.command(SRA_CMD_TOGGLE_ACC);
    e.command(SRA_CMD_TOGGLE_ACCBASS);
    e.chord(7,CHORD_X13);
    t.to(e,202);
    assert(t.backing()>0);
    e.command(SRA_CMD_SYNC_START);
    assert(!t.backing() && !e.status().chord_active && e.status().playing);
    int d=t.drum;
    t.to(e,300);
    assert(!t.backing() && t.drum>d);
    e.chord(4,CHORD_XM7);
    t.to(e,312);
    e.command(SRA_CMD_STOP);
    assert(!t.backing() && t.playing(0));
    e.midi(0xb0,64,127);
    e.solo(80,0);
    e.command(SRA_CMD_START);
    t.to(e,330);
    e.command(SRA_CMD_FILL_D);
    t.to(e,394);
    assert(e.loadStyle(style.data(),style.size()));
    for(int ch=0;ch<16;++ch) assert(!t.playing(ch));
    peak(e,2400);
    assert(peak(e,12000)==0);
    e.panic();
    e.setMidiOut(nullptr,nullptr);
}

static void longLoop() {
    jam::detail::Recorder r;
    r.arm(-1,96);
    r.input({0,3,0},0);
    for (int i=0;i<4096*96;++i) r.tick();
    assert(r.info().mode==3 && r.info().bars==4096 && r.info().bar==1);
    for (int i=0;i<4096*96;++i) r.tick();
    assert(r.info().bar==1 && r.info().progress==0.f);
}
static void jazzKeys(Engine& e) {
    const char* names[]={"C7b9","C7#9","C13","C7#11","C7b13"};
    const int color[]={61,63,69,66,68};
    for (int i=0;i<5;++i) {
        for(int n:{48,52,58,color[i]}) e.midi(0x92,n,100);
        peak(e,2000);
        assert(name(e)==names[i]);
        for(int n:{48,52,58,color[i]}) e.midi(0x82,n,0);
    }
}
static void tenMinutes(Engine& e,const Bytes& style) {
    Trace t;
    e.setMidiOut(Trace::send,&t);
    e.prepare(44100);
    assert(e.loadStyle(style.data(),style.size()));
    e.tempo(120);
    e.chord(0,CHORD_XMAJ7);
    e.command(SRA_CMD_START);
    for (int s=0;s<600;++s) {
        e.chord((s*7)%12,s%CHORD_COUNT);
        if (s%8==2) e.command(SRA_CMD_FILL_A+s/8%4);
        if (s%33==12) e.command(SRA_CMD_SYNC_START);
        if (s%20==3) e.command(SRA_CMD_BREAK);
        e.render(nullptr,nullptr,44100);
        assert(e.status().playing && std::abs(t.pulse-(s+1)*48)<=1);
    }
    assert(t.pulse==28800);
    e.command(SRA_CMD_STOP);
    e.render(nullptr,nullptr,2205);
    assert(peak(e,11025)==0);
    e.setMidiOut(nullptr,nullptr);
    std::puts("PASS: 600 s at 44.1 kHz, 28,800 MIDI clocks and silence after stop.");
}
int main(int argc,char**argv) {
    assert(argc>=3);
    Engine e;
    const auto sf=read(argv[1]);
    assert(!e.loadFont(nullptr,0) && !e.loadStyle(nullptr,0));
    bankLifecycle(sf,e);
    longLoop();
    const auto first=read(argv[2]);
    assert(e.loadStyle(first.data(),first.size()));
    jazzKeys(e);
    releaseAndSwitch(e,first);
    if (std::getenv("LONG_TEST")) tenMinutes(e,first);
    Trace t{};
    e.setMidiOut(Trace::send,&t);
    e.effects(.28f,.2f);
    for (int k=2;k<argc;++k) {
        e.panic();
        auto style=read(argv[k]);
        assert(e.loadStyle(style.data(),style.size()));
        e.prepare(k%2?44100:48000);
        e.chord(0,CHORD_XMAJ7);
        assert(name(e)=="Cmaj7" && !e.status().playing);
        t={};
        e.command(SRA_CMD_START);
        float level=peak(e,48000);
        assert(level>.0001f && level<=1 && t.drum && t.bass && t.acc);
        assert(e.status().active_slot==1);
        assert(!e.loadStyle(style.data(),16));
        assert(e.status().playing && name(e)=="Cmaj7");
        std::printf("%s: %.3f\n",argv[k],level);
        e.panic();
        assert(peak(e,512)==0 && !e.status().playing);
    }
    e.prepare(48000);
    assert(e.loadStyle(first.data(),first.size()));
    for(int chord=0;chord<CHORD_COUNT;++chord) {
        for (int root=0;root<12;++root) {
            e.chord(root,chord,(root+2)%12);
            assert(name(e).find('/')!=std::string::npos);
        }
    }
    e.chord(7,CHORD_X7B9);
    assert(name(e)=="G7b9");
    e.tempo(120);
    e.command(SRA_CMD_SYNC_START);
    assert(e.status().sync_start);
    for(int note:{40,43,48,47}) e.midi(0x91,note,110);
    peak(e,2000);
    assert(e.status().playing && name(e)=="Cmaj7/E");
    for(int note:{40,43,48,47}) e.midi(0x81,note,0);
    e.midi(0x91,80,110);
    assert(t.key==1);
    e.midi(0x81,80,0);
    e.command(SRA_CMD_STOP);
    e.solo(47,100);
    e.command(SRA_CMD_TRANSPOSE_UP);
    e.solo(47,0);
    assert(t.lastSoloRelease==47);
    e.command(SRA_CMD_TRANSPOSE_DOWN);
    e.midi(0xc0,21,0);
    assert(e.status().melody_patch==21);
    e.split(48);
    e.midi(0x91,49,110);
    assert(t.key==3);
    e.midi(0x81,49,0);
    e.panic();
    e.tempo(120);
    e.loop(1);
    t={};
    assert(e.loopInfo().mode==1);
    e.chord(2,CHORD_XM7);
    t.to(e,45);
    assert(e.loopInfo().mode==2);
    e.chord(7,CHORD_X13);
    t.to(e,100);
    assert(name(e)=="Dm7" && e.loopInfo().mode==3);
    t.to(e,150);
    assert(name(e)=="G13");
    e.tempo(164);
    t.to(e,200);
    assert(name(e)=="Dm7");
    e.command(SRA_CMD_STOP);
    assert(!e.loopInfo().mode && !e.status().playing);
    e.loop(-1);
    t={};
    e.chord(0,CHORD_X9);
    t.to(e,118);
    e.chord(7,CHORD_X7S9);
    t.to(e,165);
    e.loop(-2);
    assert(e.loopInfo().bars==2);
    t.to(e,194);
    assert(name(e)=="C9" && e.loopInfo().mode==3);
    e.loop(0);
    e.panic();
    for(int i=0;i<4;i++) {
        const int main[]={1,3,7,9}, fill[]={2,4,8,10};
        e.command(SRA_CMD_MAIN_A);
        e.command(SRA_CMD_START);
        t={};
        t.to(e,20);
        e.command(SRA_CMD_FILL_A+i);
        t.to(e,42);
        assert(e.status().active_slot==fill[i]);
        t.to(e,100);
        assert(e.status().active_slot==main[i]);
        e.command(SRA_CMD_STOP);
    }
    for(int part=1;part<=4;++part) e.mix(part,0.f);
    e.panic();
    e.command(SRA_CMD_START);
    assert(peak(e,22000)<.0001f);
    e.mix(1,1);
    assert(peak(e,48000)>.0001f);
    e.mix(0,0);
    peak(e,24000);
    assert(peak(e,12000)<.0001f);
    std::puts("PASS: audio, shared bank lifetime, import rollback, MIDI releases, 324 chords, split, loops, fills, mixer and panic.");
}
