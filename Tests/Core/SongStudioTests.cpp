// SPDX-License-Identifier: AGPL-3.0-only
#include "MidiSong.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>
using namespace jam;
static std::vector<char> readBytes(const char* path){
    std::ifstream f(path,std::ios::binary);
    return {std::istreambuf_iterator<char>(f),{}};
}
static double energy(Engine& e,int blocks=8){
    double total=0;
    while(blocks--){
        float l[480],r[480];
        e.render(l,r,480);
        for(int i=0;i<480;++i){
            assert(std::isfinite(l[i]+r[i]));
            total+=l[i]*l[i]+r[i]*r[i];
        }
    }
    return total;
}
int main(int argc,char**argv){
    assert(argc==4);
    auto sf=readBytes(argv[1]),data=readBytes(argv[3]);
    auto song=std::make_shared<MidiSong>();
    assert(MidiSong::read(data.data(),data.size(),*song)==MidiSong::Error::none);
    assert(song->parts.size()==4 && song->parts[0].patch==26);
    auto engine=std::make_unique<Engine>();
    assert(engine->loadFont(sf.data(),sf.size()));
    assert(engine->loadStudio(argv[2],true));
    SongDeck deck(song,std::move(engine));
    Engine& e=*deck.synth;
    e.effects(0,0);
    for(int sr:{44100,48000}){
        deck.prepare(sr);deck.rewind();
        e.setStudioMask(studioParts::all);
        // The two guitar parts share MIDI channel 1 and the same pitch.
        e.songEvent(0xc0,26,0);
        e.setTrackGain(0,0);e.setTrackGain(1,1);
        e.songEvent(0x90,60,96,0);
        assert(energy(e)<1e-8);
        e.songEvent(0x90,60,96,1);
        assert(energy(e)>.001);
        e.songEvent(0x80,60,0,0);
        assert(energy(e)>.001);
        e.setTrackGain(1,0);energy(e,4);
        assert(energy(e)<1e-8);
        e.setTrackGain(1,1);assert(energy(e)>.001);
        assert(e.setInstrument(1,24));
        e.setStudioMask(0);e.songEvent(0x80,60,0,1);
        energy(e,120);assert(energy(e)<1e-8);
        e.setStudioMask(studioParts::all);
        e.setTrackGain(0,1);
        assert(e.setInstrument(1,-1));
        // Check that all five guitar programs route differently from TSF,
        // including a forced guitar patch on the file's piano part.
        for(int program:{26,27,24,29,30}){
            double result[2]{};
            for(int k=0;k<2;++k){
                e.resetSong();e.setStudioMask(k?studioParts::all:0);
                assert(e.setInstrument(1,program));
                e.songEvent(0x92,62,100,1);
                result[k]=energy(e);
                assert(result[k]>.001);
            }
            assert(std::abs(result[0]-result[1])>.0001);
        }
        assert(e.setInstrument(1,-1));
        deck.rewind();assert(energy(e)<1e-8);
        deck.play(true);deck.seek(4.6);
        float l[480],r[480];
        deck.render(l,r,480);assert(deck.state.position>4.6);
        deck.play(false);deck.render(l,r,480);
        for(int i=0;i<480;++i)assert(!l[i]&&!r[i]);
        deck.state.repeat=true;deck.seek(deck.state.duration-.003);deck.play(true);
        deck.render(l,r,480);assert(deck.state.playing&&deck.state.position<.01);
        deck.rewind();assert(energy(e)<1e-8);
    }
    std::puts("PASS: MIDI sfizz guitars, same-pitch track isolation, live switches, mute, seek, pause, repeat and reset.");
}
