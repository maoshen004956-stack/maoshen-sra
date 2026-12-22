// SPDX-License-Identifier: AGPL-3.0-only
#include "MidiSong.h"
#include <cassert>
#include <fstream>
#include <iostream>

using namespace jam;
using Bytes=std::vector<unsigned char>;
using Error=MidiSong::Error;
static Bytes file(const char* path) {
    std::ifstream in(path,std::ios::binary);
    assert(in);
    in.seekg(0,std::ios::end);
    Bytes data(static_cast<size_t>(in.tellg()));
    in.seekg(0);
    in.read(reinterpret_cast<char*>(data.data()),data.size());
    assert(in);
    return data;
}
static std::vector<float> check(const char* path,std::shared_ptr<const MidiSong> song) {
    auto engine=std::make_unique<Engine>();
    auto bank=file(path);
    assert(engine->loadFont(bank.data(),bank.size()));
    SongDeck deck(song,std::move(engine));
    deck.prepare(48000);
    std::vector<float> left(4800),right(4800);
    auto render=[&]{
        deck.render(left.data(),right.data(),4800);
        double power=0;
        for(auto v:left){assert(std::isfinite(v));power+=v*v;}
        return power;
    };
    deck.play(true);
    assert(render()>0 && deck.state.levels[3]>0);
    auto sound=left;
    auto time=deck.state.position;
    deck.play(false);assert(render()==0 && deck.state.position==time);
    deck.play(true);assert(render()>0 && deck.state.position>time);
    deck.seek(8.1);assert(render()>0 && std::abs(deck.state.position-8.2)<.0001);
    deck.seek(song->duration-.05);render();
    assert(!deck.state.playing && deck.state.position==song->duration && render()==0);
    deck.play(true);assert(render()>0 && deck.state.position<.11);
    deck.state.repeat=true;deck.seek(song->duration-.05);
    assert(render()>0 && deck.state.playing && std::abs(deck.state.position-.05)<.0001);
    std::cout<<path<<" OK\n";
    return sound;
}
// Two named tracks deliberately share channel, key, onset and instrument.
// A channel fader would silence both, or the first key-up would cut both off.
static void checkMixer(const char* path) {
    Bytes smf={'M','T','h','d',0,0,0,6,0,1,0,2,0,100};
    for(int i=0;i<2;++i) {
        Bytes data={0,255,3,1,(unsigned char)('A'+i),0,255,4,3,'K','e','y',
                    0,144,60,72,(unsigned char)(i?120:48),128,60,0,0,255,47,0};
        smf.insert(smf.end(),{'M','T','r','k',0,0,0,(unsigned char)data.size()});
        smf.insert(smf.end(),data.begin(),data.end());
    }
    auto song=std::make_shared<MidiSong>();
    assert(MidiSong::read(smf.data(),smf.size(),*song)==Error::none);
    assert(song->parts.size()==2 && song->channels==1);
    assert(song->parts[0].name=="A" && song->parts[1].name=="B" && song->parts[1].instrument=="Key");
    auto engine=std::make_unique<Engine>();
    auto bank=file(path);
    assert(engine->loadFont(bank.data(),bank.size()));
    SongDeck deck(song,std::move(engine));
    deck.prepare(48000);
    float left[4800],right[4800];
    auto render=[&](int skip=0){
        deck.render(left,right,4800);
        double power=0;
        for(int i=skip;i<4800;++i)power+=left[i]*left[i];
        return power;
    };
    auto initial=[&](float a,float b) {
        deck.rewind();deck.play(true);
        deck.synth->setTrackGain(0,a);deck.synth->setTrackGain(1,b);
        return render();
    };
    double one=initial(1,0);
    assert(one>0 && initial(0,0)==0);
    assert(std::abs(initial(.5f,0)/one-.25)<.001);
    assert(std::abs(initial(0,1)/one-1.)<.001);
    assert(std::abs(initial(1,1)/one-4.)<.001);
    deck.synth->setTrackGain(0,0);
    deck.synth->setTrackGain(1,0);
    assert(render(250)==0); // active notes fade out within 4 ms
    deck.synth->setTrackGain(1,1);
    assert(render(250)>0 && render()>0);
    deck.seek(.32);assert(render()>0);
    deck.synth->setTrackGain(1,0);deck.seek(.32);assert(render()==0);
    deck.synth->setTrackGain(0,1);deck.seek(.12);assert(render()>0);
    deck.seek(.32);assert(render()==0);
    std::cout<<"Shared-channel tracks: gain, mute, held notes and seek passed\n";
}
// Listen to one track at a time with two identical notes on the same channel.
// Verify that the unaffected track is sample-identical, not just non-silent.
static void checkVoices(const char* path) {
    auto e=std::make_unique<Engine>();
    auto data=file(path);
    assert(e->loadFont(data.data(),data.size()));
    e->resetSong();
    auto all=e->instruments();
    for(int k:{0,25,40,128*128,128*128+32})
        assert(std::any_of(all.begin(),all.end(),[k](auto& p){return p.key==k;}));
    auto chord=[&](int selected,int listen,int program,int ch=0){
        e->resetSong();
        assert(e->setInstrument(0,selected));
        e->setTrackGain(0,listen==0);
        e->setTrackGain(1,listen==1);
        e->songEvent(0xc0|ch,program,0,1);
        int note=ch==9?38:60;
        for(int i=0;i<2;++i)e->songEvent(0x90|ch,note,89,i);
        std::vector<float> a(4800),b(4800);
        e->render(a.data(),b.data(),int(a.size()));
        assert(std::any_of(a.begin(),a.end(),[](float s){return std::abs(s)>.0001f;}));
        return a;
    };
    auto piano=chord(-1,0,0);
    auto guitar=chord(25,0,0);
    auto violin=chord(-1,0,40);
    assert(guitar!=piano && guitar!=violin && piano!=violin);
    assert(chord(25,1,0)==piano && chord(25,1,40)==violin);
    assert(chord(25,0,40)==guitar && chord(-1,0,25)==guitar);
    assert(chord(128*128+32,0,0,9)==chord(-1,0,32,9));
    assert(chord(25,0,0,9)==chord(-1,0,0,9));
    assert(!e->setInstrument(-1,25) && !e->setInstrument(0,0x7fffff));
    // Program changes are tracked while overridden. Seeking and rewinding
    // must preserve the override, and clearing it must restore the current part.
    auto midi=std::make_shared<MidiSong>();
    midi->parts.resize(1);midi->duration=2;
    midi->events={{0,192,40,0,0},{.1,144,60,89,0},{.4,128,60,0,0}};
    SongDeck deck(midi,std::move(e));
    deck.prepare(48000);deck.play(true);
    auto seek=[&]{
        deck.seek(.2);
        std::vector<float> a(4800),b(4800);
        deck.render(a.data(),b.data(),4800);
        assert(deck.state.programs[0]==40);
        return a;
    };
    assert(deck.synth->setInstrument(0,25) && seek()==guitar);
    assert(deck.synth->setInstrument(0,-1) && seek()==violin);
    std::cout<<"Track instruments: channel isolation, MIDI programs, drum kits and seek passed\n";
}
static void checkClock(std::shared_ptr<const MidiSong> song) {
    assert(song->beats.size()==32 && song->beats.front().accent);
    assert(song->beats[16].accent && !song->beats[17].accent);
    assert(std::abs(song->beats[17].time-8.6)<1e-8);
    // The click should work even with no soundfont, without allocating or
    // commandeering a channel used by the file.
    SongDeck deck(song,std::make_unique<Engine>());
    deck.prepare(48000);deck.play(true);
    auto run=[&](int frames){
        std::vector<float> a(frames),b(frames);
        deck.render(a.data(),b.data(),frames);
        assert(a==b);
        return a;
    };
    auto silent=[](const auto& audio){return std::all_of(audio.begin(),audio.end(),[](float f){return f==0;});};
    assert(deck.state.bpm==120 && silent(run(48000)));
    deck.rewind();deck.synth->setClickGain(.65f);
    deck.setBpm(96);
    assert(std::abs(deck.state.speed-.8)<1e-8 && deck.state.bpm==96);
    // 96 quarter notes/min -> 30,000 samples per quarter.
    auto audio=run(30000);
    assert(!silent(audio) && audio[1]!=0 && audio.back()==0);
    assert(run(4)[1]!=0);
    deck.play(false);auto pos=deck.state.position;
    assert(silent(run(1024)) && deck.state.position==pos);
    deck.play(true);deck.seek(8.3);
    assert(std::abs(deck.state.bpm-80)<1e-6);
    assert(silent(run(18000)) && run(2)[1]!=0);
    deck.setBpm(0);assert(std::abs(deck.state.bpm-100)<1e-6);
    deck.seek(.25);assert(silent(run(2400)));
    deck.setBpm(60);assert(silent(run(19200)) && run(2)[1]!=0);
    deck.synth->setClickGain(0);assert(silent(run(96000)));
    deck.synth->setClickGain(.45f);deck.state.repeat=true;
    deck.seek(song->duration-.01);auto tail=run(964);
    assert(tail[959]==0 && tail[961]!=0 && deck.state.playing);
    // Tempo changes halfway through a beat. Switch from 3/4 to compound 6/8.
    Bytes track={0,255,88,4,3,2,24,8,0,144,60,80,
                 50,255,81,3,15,66,64, // 0.25 s, new tempo 60
                 129,122,255,88,4,6,3,36,8, // tick 300
                 130,44,128,60,0,0,255,47,0};
    Bytes file={'M','T','h','d',0,0,0,6,0,0,0,1,0,100,'M','T','r','k',0,0,0,(unsigned char)track.size()};
    file.insert(file.end(),track.begin(),track.end());
    MidiSong parsed;
    assert(MidiSong::read(file.data(),file.size(),parsed)==Error::none);
    assert(parsed.beats.size()==5);
    assert(std::abs(parsed.beats[1].time-.75)<1e-8);
    assert(parsed.beats[3].accent && std::abs(parsed.beats[4].time-4.25)<1e-8);
    std::cout<<"Metronome: mute, tempo curve, meter, seek and repeat passed\n";
}
static void checkMaps(const char* path) {
    auto data=file(path);
    Engine e;
    assert(e.loadFont(data.data(),data.size()));
    auto play=[&](int ch,int msb,int lsb,int pc,int key,bool xg=false,int forced=-1) {
        e.resetSong(xg);
        assert(e.setInstrument(0,forced));
        e.songEvent(0xb0|ch,0,msb);
        e.songEvent(0xb0|ch,32,lsb);
        e.songEvent(0xc0|ch,pc,0);
        e.songEvent(0x90|ch,key,100);
        std::vector<float> audio(4800);
        e.render(audio.data(),nullptr,int(audio.size()));
        assert(std::any_of(audio.begin(),audio.end(),[](float s){return std::abs(s)>.0001f;}));
        return audio;
    };
    for(auto [pc,gm]:{std::pair{0,24},{1,25},{3,27},{6,26},{17,33},{18,34},{49,48},{82,66}}) {
        int key=gm==33 || gm==34?41:60;
        auto want=play(2,0,0,gm,key);
        assert(play(2,8,0,pc,key,true)==want);
    }
    auto gm=play(2,0,0,17,60);
    assert(play(2,8,0,17,60)==gm); // unmarked GS, not XG
    assert(play(2,8,0,17,60,true,17)==gm);
    assert(play(2,1,0,17,60)==gm); // bank 128 cannot turn into a drum track
    auto hat=play(9,0,0,0,42);
    assert(play(9,127,8,73,13)==hat);
    auto kick=play(9,0,0,0,36);
    assert(play(9,127,9,81,12)==kick);
    assert(play(9,127,9,82,4)==kick);
    auto electroHat=play(9,0,0,24,42);
    assert(play(9,127,0,83,82)==electroHat);
    auto brush=play(9,0,0,40,38);
    assert(play(9,127,9,76,23)==brush);
    auto bongo=play(9,0,0,0,60);
    assert(play(8,126,8,45,36)==bongo);
    assert(e.songDrums(8));
    e.songEvent(0xb8,0,0);
    assert(e.songDrums(8)); // only a program change commits the pending bank
    e.songEvent(0xc8,33,0);
    assert(!e.songDrums(8) && e.songProgram(8)==33);
    e.resetSong();
    assert(e.songDrums(9) && !e.songDrums(8));
    std::cout<<"Mapped samples match GM references: "<<path<<"\n";
}

int main(int argc,char** argv) {
    assert(argc>=3);
    MidiSong song;
    auto read=[&](const Bytes& b){return MidiSong::read(b.data(),b.size(),song);};
    Bytes smf={'M','T','h','d',0,0,0,6,0,0,0,1,0,100,'M','T','r','k',0,0,0,11,
               0,144,60,100,100,60,0,0,255,47,0};
    assert(read(smf)==Error::none && song.events.size()==2);
    assert(song.events[1].time==.5 && song.events[1].b==0);
    smf[12]=231;smf[13]=4;
    assert(read(smf)==Error::none && song.events[1].time==1);
    auto padded=smf;
    padded.insert(padded.end(),{13,10,0});
    assert(read(padded)==Error::none);
    padded.push_back(1);
    assert(read(padded)==Error::malformed);
    smf[9]=2;assert(read(smf)==Error::unsupported);smf[9]=0;
    smf[25]=0;assert(read(smf)==Error::empty);
    smf[23]=0;assert(read(smf)==Error::malformed);
    assert(MidiSong::read(nullptr,MidiSong::maxBytes+1,song)==Error::limit);
    Bytes multi={'M','T','h','d',0,0,0,6,0,0,0,1,0,100,'M','T','r','k',0,0,0,15,
                 0,195,24,0,147,60,80,0,153,36,90,0,255,47,0};
    assert(read(multi)==Error::none && song.parts.size()==2 && song.splitChannels);
    assert(song.parts[0].patch==24 && song.parts[0].channel==3 && song.parts[1].channel==9);
    Bytes xg={'M','T','h','d',0,0,0,6,0,0,0,1,0,100,'M','T','r','k',0,0,0,0,
              0,0xf0,8,0x43,0x10,0x4c,0,0,0x7e,0,0xf7,
              0,0xb1,0,8,0,0xb1,32,2,0,0xc1,17,0,0x91,41,90,
              0,0xb8,0,126,0,0xc8,45,0,0x98,36,100,0,255,47,0};
    xg[21]=static_cast<unsigned char>(xg.size()-22);
    assert(read(xg)==Error::none && song.xg && song.parts.size()==2);
    assert(song.parts[0].patch==33 && !song.parts[0].drumsOnly());
    assert(song.parts[1].drumsOnly() && song.parts[1].channel==8);
    for(int n=2;n<argc;++n)checkMaps(argv[n]);
    checkMixer(argv[2]);
    for(int n=2;n<argc;++n)checkVoices(argv[n]);
    auto demo=file(argv[1]);
    for(size_t n=0;n<demo.size();++n)
        assert(MidiSong::read(demo.data(),n,song)==Error::malformed);
    assert(read(demo)==Error::none && song.tracks==5 && song.channels==4);
    assert(song.parts.size()==4 && song.parts[0].name=="钢琴主旋律" && song.parts[3].name=="流行鼓组");
    assert(std::abs(song.duration-18.35)<.0001);
    auto shared=std::make_shared<MidiSong>(song);
    checkClock(shared);
    auto a=check(argv[2],shared);
    if(argc>3) assert(check(argv[3],shared)!=a);
    std::cout<<"MIDI song tests passed\n";
}
