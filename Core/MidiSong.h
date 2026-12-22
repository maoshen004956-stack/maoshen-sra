// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "Engine.h"
#include "VoiceMap.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>
#include <map>

namespace jam {

// The file parser runs on a worker. Only timestamped channel messages reach the
// renderer. Meta messages and SysEx are never forwarded to physical devices.
struct MidiSong {
    struct Event { double time; int status, a, b, track; };
    struct Track {
        int source=0, channel=-1, patch=0;
        unsigned channels=0;
        bool hasDrums=false,hasMelody=false;
        bool drumsOnly() const { return hasDrums && !hasMelody; }
        std::string name, instrument;
    };
    std::vector<Track> parts;
    bool splitChannels=false, xg=false;
    std::vector<Event> events;
    struct Pulse { double time; bool accent; };
    struct Tempo { double time,bpm; };
    std::vector<Pulse> beats;
    std::vector<Tempo> tempos{{0,120}};
    double bpmAt(double seconds) const {
        auto it=std::upper_bound(tempos.begin(),tempos.end(),seconds,
            [](double pos,const Tempo& t){return pos<t.time;});
        return (it==tempos.begin()?*it:*std::prev(it)).bpm;
    }
    double duration=0;
    int tracks=0, channels=0;
    static constexpr std::size_t maxBytes=8u*1024*1024;
    enum class Error { none, malformed, unsupported, empty, limit };

    static Error read(const void* data, std::size_t size, MidiSong& out) {
        if (size>maxBytes) return Error::limit;
        if (!data || size<14 || std::memcmp(data,"MThd",4)) return Error::malformed;
        using Byte=std::uint8_t;
        const auto* bytes=static_cast<const Byte*>(data);
        auto be=[](const Byte* p,int n) {
            std::uint32_t v=0;
            while(n--) v=(v<<8)|*p++;
            return v;
        };
        const auto header=be(bytes+4,4);
        if (header<6 || header>size-8) return Error::malformed;
        const int type=be(bytes+8,2), tracks=be(bytes+10,2), division=be(bytes+12,2);
        if (type>1) return Error::unsupported;
        if (tracks==0 || (type==0 && tracks!=1) || !division) return Error::malformed;
        if (tracks>Engine::maxSongTracks) return Error::limit;
        const bool smpte=(division & 0x8000)!=0;
        double tickLength=.5/division;
        if (smpte) {
            const int fps=256-(division>>8), tpf=division&255;
            if (!tpf || (fps!=24 && fps!=25 && fps!=29 && fps!=30)) return Error::malformed;
            tickLength=1.0/((fps==29?30000.0/1001:fps)*tpf);
        }
        MidiSong result;
        result.tracks=tracks;
        std::vector<Event> raw;
        std::vector<Track> info(tracks);
        std::size_t pos=8+header;
        unsigned count=0;
        std::uint64_t last=0;
        bool used[16]{};
        for (int track=0;track<tracks;++track) {
            info[track].source=track;
            if (size-pos<8 || std::memcmp(bytes+pos,"MTrk",4)) return Error::malformed;
            const auto length=be(bytes+pos+4,4);
            pos+=8;
            if (length>size-pos) return Error::malformed;
            const auto end=pos+length;
            int running=0;
            std::uint64_t tick=0;
            auto vlq=[&](std::uint32_t& value) {
                value=0;
                for(int n=0;n<4 && pos<end;++n) {
                    const Byte b=bytes[pos++];
                    value=(value<<7)|(b&127);
                    if (!(b&128)) return true;
                }
                return false;
            };
            while (pos<end) {
                if (++count>500000) return Error::limit;
                std::uint32_t delta=0;
                if (!vlq(delta) || pos==end) return Error::malformed;
                tick+=delta;
                int s=running;
                if (bytes[pos]&128) s=bytes[pos++];
                if (s==0xff || s==0xf0 || s==0xf7) {
                    running=0;
                    if (pos==end) return Error::malformed;
                    const int meta=s==0xff ? bytes[pos++] : -1;
                    std::uint32_t len=0;
                    if (!vlq(len) || len>end-pos) return Error::malformed;
                    // Only recognise XG System On. Never forward SysEx.
                    if(s==0xf0 && len==8 && bytes[pos]==0x43 && (bytes[pos+1]&0xf0)==0x10 &&
                       bytes[pos+2]==0x4c && !bytes[pos+3] && !bytes[pos+4] &&
                       bytes[pos+5]==0x7e && !bytes[pos+6] && bytes[pos+7]==0xf7)
                        result.xg=true;
                    if (meta==0x51) {
                        if (len!=3 || !be(bytes+pos,3)) return Error::malformed;
                        raw.push_back({double(tick),0,int(be(bytes+pos,3)),0,track});
                    } else if(meta==0x58 && len>=2 && bytes[pos] && bytes[pos+1]<=6) {
                        raw.push_back({double(tick),-1,bytes[pos],1<<bytes[pos+1],track});
                    } else if((meta==3 || meta==4) && len) {
                        auto& field=meta==3 ? info[track].name : info[track].instrument;
                        if(field.empty()) {
                            auto* text=reinterpret_cast<const char*>(bytes+pos);
                            std::string value(text,std::min<unsigned>(1024,len));
                            for(auto& c:value)if(static_cast<unsigned char>(c)<32)c=' ';
                            if(value.find_first_not_of(' ')!=std::string::npos)field=std::move(value);
                        }
                    }
                    pos+=len;
                    if (meta==0x2f) {
                        if(len) return Error::malformed;
                        pos=end;
                    }
                    continue;
                }
                if (s<128 || s>=240) return Error::malformed;
                running=s;
                const int kind=s&240;
                const bool single=kind==0xc0 || kind==0xd0;
                if (end-pos<(single?1u:2u)) return Error::malformed;
                int a=bytes[pos++], b=single?0:bytes[pos++];
                if ((a|b)&128) return Error::malformed;
                if (kind==0x90 && b>0) {
                    used[s&15]=true;
                    info[track].channels|=1u<<(s&15);
                }
                raw.push_back({double(tick),s,a,b,track});
            }
            last=std::max(last,tick);
        }
        // Some sequencers append DOS line endings or NUL padding.
        while(pos<size && (bytes[pos]==13 || bytes[pos]==10 || bytes[pos]==0))++pos;
        if (pos!=size) return Error::malformed;
        for (bool u:used) if (u) ++result.channels;
        if (!result.channels) return Error::empty;
        // SMF 0 stores all parts in one track. Split it by active channel.
        // For SMF 1, preserve file order and omit tempo/text-only tracks.
        result.splitChannels=type==0 && result.channels>1;
        std::array<int,Engine::maxSongTracks> partFor;
        partFor.fill(-1);
        if(result.splitChannels) {
            for(int ch=0;ch<16;++ch)if(used[ch]) {
                partFor[ch]=int(result.parts.size());
                result.parts.push_back(info.front());
                result.parts.back().channels=1u<<ch;
            }
        } else {
            for(auto& t:info)if(t.channels) {
                partFor[t.source]=int(result.parts.size());
                result.parts.push_back(std::move(t));
            }
        }
        int programs[16]{};
        voices::Bank pending[16]{}, active[16]{};
        std::stable_sort(raw.begin(),raw.end(),[](auto& a,auto& b){return a.time<b.time;});
        double seconds=0,previous=0;
        // Build the click grid off the audio thread. Carry fractions of a
        // quarter across tempo changes, including those between two beats.
        double gridTime=0,quarter=0,nextQuarter=0,unit=1;
        int perBar=4,beat=0;
        auto gridTo=[&](double endTime) {
            if(endTime>86400)return false;
            const double quarterSec=60/result.tempos.back().bpm;
            const double endQuarter=quarter+(endTime-gridTime)/quarterSec;
            while(nextQuarter<endQuarter-1e-8) {
                if(result.beats.size()>=1000000)return false;
                double t=gridTime+(nextQuarter-quarter)*quarterSec;
                result.beats.push_back({std::max(0.,t),beat==0});
                nextQuarter+=unit;
                beat=(beat+1)%perBar;
            }
            gridTime=endTime;quarter=endQuarter;
            return true;
        };
        for (auto event:raw) {
            seconds+=(event.time-previous)*tickLength;
            previous=event.time;
            if (event.status<=0) {
                if(!gridTo(seconds))return Error::limit;
                if(event.status==0) {
                    if(!smpte) tickLength=event.a/(1000000.0*division);
                    const double bpm=60000000.0/event.a;
                    if(seconds==result.tempos.back().time)result.tempos.back().bpm=bpm;
                    else result.tempos.push_back({seconds,bpm});
                } else {
                    bool compound=event.b==8 && event.a>=6 && event.a%3==0;
                    unit=compound?1.5:4.0/event.b;
                    perBar=compound?event.a/3:event.a;
                    nextQuarter=quarter;beat=0;
                }
                continue;
            }
            event.time=seconds;
            const int ch=event.status&15;
            event.track=partFor[result.splitChannels?ch:event.track];
            if((event.status&240)==0xb0)pending[ch].control(event.a,event.b);
            if((event.status&240)==0xc0) {
                active[ch]=pending[ch];
                programs[ch]=event.a;
            }
            if((event.status&240)==0x90 && event.b) {
                auto& t=result.parts[event.track];
                const bool drum=voices::drums(ch,active[ch].msb,true);
                if(t.channel<0 || (!drum && !t.hasMelody)) {
                    t.channel=ch;
                    t.patch=drum?voices::kit(active[ch].msb,programs[ch]):
                                 voices::melodic(active[ch],programs[ch],result.xg);
                }
                if(drum)t.hasDrums=true;
                else t.hasMelody=true;
            }
            auto n=result.events.size();
            if(n>=2048 && seconds-result.events[n-2048].time<.01) return Error::limit;
            result.events.push_back(event);
        }
        const double endTime=seconds+(double(last)-previous)*tickLength;
        if(!gridTo(endTime))return Error::limit;
        result.duration=std::max(seconds+.8,endTime);
        if (result.duration>86400) return Error::limit;
        out=std::move(result);
        return Error::none;
    }
};

struct SongStatus {
    // Position/duration are always expressed in source seconds.
    double position=0, duration=0, speed=1, bpm=120;
    float pulse=0;
    std::array<int,16> programs{};
    bool playing=false, repeat=false;
    std::array<float,Engine::maxSongTracks> levels{};
};

// One voice set for the song. A paused deck retains its envelopes and pedal
// state without advancing a single frame. Seek reconstructs state on the UI thread.
class SongDeck {
public:
    std::shared_ptr<const MidiSong> song;
    std::unique_ptr<Engine> synth;
    SongStatus state;
    SongDeck(std::shared_ptr<const MidiSong> file,std::unique_ptr<Engine> engine)
        :song(std::move(file)),synth(std::move(engine)) {
        state.duration=song->duration;
        rewind();
    }
    void prepare(double hz) { rate=hz; synth->prepare(hz); }
    void setSpeed(double ratio) {
        if(!std::isfinite(ratio))return;
        state.speed=std::clamp(ratio,1./16,16.);
        state.bpm=state.speed*song->bpmAt(state.position);
    }
    // Zero restores the original tempo map. Change timing, never sample pitch.
    void setBpm(double bpm) {
        setSpeed(bpm==0?1.:std::clamp(bpm,20.,300.)/song->bpmAt(state.position));
    }
    void rewind() {
        synth->resetSong(song->xg); cursor=0;
        state.position=0; state.levels.fill(0);
        beatCursor=0;state.pulse=0;state.programs.fill(0);
        state.bpm=state.speed*song->bpmAt(0);
    }
    void play(bool enabled) {
        if(enabled && state.position>=state.duration) rewind();
        state.playing=enabled;
    }
    void seek(double time) {
        if(!std::isfinite(time)) return;
        rewind();
        state.position=std::clamp(time,0.0,state.duration);
        beatCursor=std::lower_bound(song->beats.begin(),song->beats.end(),state.position-1e-8,
            [](const MidiSong::Pulse& p,double t){return p.time<t;})-song->beats.begin();
        state.bpm=state.speed*song->bpmAt(state.position);
        if(state.position>=state.duration) { state.playing=false;return; }
        // Reconstruct only notes encountered before the seek; keep coincident
        // pitches on different tracks distinct. Never allocate in render().
        std::map<int,int> held[16];
        bool pedal[16]{};
        while(cursor<song->events.size() && song->events[cursor].time<state.position) {
            auto e=song->events[cursor++];
            int ch=e.status&15, kind=e.status&240;
            int key=e.track*128+e.a;
            if(kind==0x90 && e.b) {
                if(!synth->songDrums(ch))held[ch][key]=e.b;
            }
            else if(kind==0x80 || kind==0x90) {
                auto it=held[ch].find(key);
                if(it!=held[ch].end()) {
                    if(pedal[ch])it->second=-std::abs(it->second);
                    else held[ch].erase(it);
                }
            } else {
                if(kind==0xb0) {
                    if(e.a==64 || e.a==121) {
                        pedal[ch]=e.a==64 && e.b>=64;
                        if(!pedal[ch]) {
                            for(auto it=held[ch].begin();it!=held[ch].end();)
                                if(it->second<0)it=held[ch].erase(it);else ++it;
                        }
                    }
                    if(e.a==120 || e.a==123) held[ch].clear();
                }
                synth->songEvent(e.status,e.a,e.b,e.track);
                if((e.status&240)==0xc0)state.programs[e.status&15]=synth->songProgram(e.status&15);
            }
        }
        for(int ch=0;ch<16;++ch) for(auto [key,vel]:held[ch]) {
            if(synth->songDrums(ch))continue;
            synth->songEvent(0x90|ch,key%128,std::abs(vel),key/128);
            if(vel<0) synth->songEvent(0x80|ch,key%128,0,key/128);
        }
    }
    void render(float* left,float* right,int frames) {
        std::fill_n(left,frames,0.f);std::fill_n(right,frames,0.f);
        if(!state.playing) return;
        const float decay=float(std::exp(-frames/(.22*rate)));
        for(size_t i=0;i<song->parts.size();++i)state.levels[i]*=decay;
        state.pulse*=decay;
        const double step=state.speed/rate;
        while(frames>0 && state.playing) {
            while(beatCursor<song->beats.size() && song->beats[beatCursor].time<=state.position+.5*step) {
                bool accent=song->beats[beatCursor++].accent;
                synth->woodblock(accent);
                state.pulse=accent?1.f:.72f;
            }
            while(cursor<song->events.size() && song->events[cursor].time<=state.position+.5*step) {
                const auto& e=song->events[cursor++];
                synth->songEvent(e.status,e.a,e.b,e.track);
                if((e.status&240)==0xc0)state.programs[e.status&15]=synth->songProgram(e.status&15);
                if((e.status&240)==0x90 && e.b) state.levels[e.track]=e.b/127.f;
            }
            double next=cursor<song->events.size()?song->events[cursor].time:state.duration;
            if(beatCursor<song->beats.size())next=std::min(next,song->beats[beatCursor].time);
            int n=int(std::clamp(std::round((next-state.position)/step),1.0,double(frames)));
            synth->render(left,right,n);
            state.position+=n*step;
            frames-=n;left+=n;right+=n;
            if (state.position+.5*step>=state.duration) {
                if(state.repeat) rewind();
                else { state.playing=false; state.position=state.duration;state.levels.fill(0); }
            }
        }
        state.bpm=state.speed*song->bpmAt(state.position);
    }
private:
    std::size_t cursor=0,beatCursor=0;
    double rate=48000;
};
}
