// SPDX-License-Identifier: AGPL-3.0-only
#include "Engine.h"
#include "DrumMap.h"
#include "VoiceMap.h"
#include "FontChecks.h"
#include "Performance.h"
#include "Space.h"
#include <mutex>
#include <map>
#include <vector>

#define STB_VORBIS_NO_STDIO
#define STB_VORBIS_NO_PUSHDATA_API
#define STB_VORBIS_MAX_CHANNELS 2
#include "../Vendor/stb_vorbis.c"
#define TSF_NO_STDIO
#define TSF_IMPLEMENTATION
#include "../Vendor/tsf.h"

namespace jam {
using detail::Chord;

namespace {
// The decoder is a template, never a playing synthesizer. TSF's copies share
// only sample data and presets. tsf_copy and tsf_close update a plain integer
// reference count, so serialize both operations off the render thread.
struct Bank {
    std::mutex guard;
    std::vector<unsigned char> bytes;
    std::unique_ptr<tsf,decltype(&tsf_close)> source{nullptr,&tsf_close};
    std::string assetID;
    int fallback=0;
};
struct ReleaseSynth {
    std::shared_ptr<Bank> bank;
    void operator()(tsf* f) const noexcept {
        const std::lock_guard<std::mutex> lock(bank->guard);
        tsf_close(f);
    }
};
using Synth = std::unique_ptr<tsf,ReleaseSynth>;
Synth loadSynth(const void* bytes,std::size_t length,const std::string& assetID) {
    static std::mutex loader;
    static std::map<std::string,std::weak_ptr<Bank>> cache;
    const std::lock_guard<std::mutex> lock(loader);
    if (!bytes || !length) return {};
    auto& recent=cache[assetID];
    auto bank=recent.lock();
    const bool reuse = bank && (assetID.empty()
        ? length==bank->bytes.size() && !std::memcmp(bytes,bank->bytes.data(),length)
        : assetID==bank->assetID);
    if (!reuse) {
        bank.reset();
        if (!detail::validFont(bytes,length)) return {};
        bank=std::make_shared<Bank>();
        bank->source.reset(tsf_load_memory(bytes,int(length)));
        if (!bank->source) return {};
        // ROM-only and empty banks cannot produce any offline audio.
        while (bank->fallback < bank->source->presetNum &&
               !bank->source->presets[bank->fallback].regionNum) ++bank->fallback;
        if (bank->fallback==bank->source->presetNum) return {};
        // Bound memory overhead. Do not retain a large imported file solely
        // as a key. Weak ownership releases all PCM with the last playback.
        if (!assetID.empty()) {
            bank->assetID=assetID;
            recent=bank;
        } else if (length<=16u*1024*1024) {
            auto* begin=static_cast<const unsigned char*>(bytes);
            bank->bytes.assign(begin,begin+length);
            recent=bank;
        }
    }
    const std::lock_guard<std::mutex> use(bank->guard);
    return Synth(tsf_copy(bank->source.get()),ReleaseSynth{bank});
}
}

struct Engine::Impl {
    using Arranger = std::unique_ptr<SraCore,decltype(&sracore_destroy)>;
    Arranger sra{nullptr,&sracore_destroy};
    Synth synth;
    detail::Space space;
    detail::Recorder recorder;
    detail::LeftHand hand;
    MidiOut sink=nullptr;
    void* context=nullptr;
    std::int64_t frame=0, clock=0;
    int rate=48000, splitPoint=72, gm=0;
    bool song=false, sync=false, running=false;
    // Dry wood block, independent of the 16 MIDI channels and the SoundFont.
    // Generate the body resonances and the short mallet attack only once,
    // on the loader thread. Read at device rate with linear interpolation.
    struct WoodBlock {
        static constexpr int samples=7680;
        std::array<float,samples+1> sound{};
        double index=samples;
        float level=0,hit=0;
        double stride=1;
        void build() {
            unsigned rng=7;
            for(int i=0;i<samples;++i) {
                double t=i/48000.;
                rng=rng*1664525u+1013904223u;
                double noise=(rng>>16)/32768.-1.;
                auto mode=[t](double hz,double decay) {
                    return std::sin(6.28318530718*hz*t)*std::exp(-decay*t);
                };
                sound[i]=float((1-std::exp(-9000*t))*(.39*mode(785,42)+.22*mode(1235,68)
                          +.14*mode(2040,114)+.095*mode(3180,220)+.22*noise*std::exp(-620*t)));
            }
        }
        float next(int rate) {
            if(index>=samples)return 0;
            int i=int(index);
            float value=sound[i]+float(index-i)*(sound[i+1]-sound[i]);
            index+=stride*48000./rate;
            return value*level*hit;
        }
    } click;
    Chord selected;
    float gain[5]={1,1,1,1,1}, smooth=1;
    int cc7[16]{}, expression[16]{};
    bool played[16][128]{};
    // TSF channels remain shared for MIDI program, pan, pedal and expression.
    // Track ownership is per voice, including layered samples and their tails.
    static constexpr int maxVoices=128;
    int owner[maxVoices]{};
    float voiceGain[maxVoices]{};
    float trackGain[Engine::maxSongTracks]{};
    int trackPreset[Engine::maxSongTracks]{};
    int sourceKey[maxVoices]{};
    int programs[16]{};
    bool yamaha=false;
    voices::Bank pending[16]{}, bank[16]{};
    bool drums(int ch) const {return voices::drums(ch,bank[ch].msb,song);}
    int localKey(int ch,int preset,int key,int velocity) const {
        if(!drums(ch))return key;
        const auto& patch=synth->presets[preset];
        // Preserve native extensions on GM/GS kits. Explicit XG percussion
        // layouts can have different meanings even for populated keys.
        bool hit=false;
        if(bank[ch].msb!=126 && (key<35 || key>81)) {
            for(int i=0;i<patch.regionNum;++i) {
                const auto& r=patch.regions[i];
                if(key>=r.lokey && key<=r.hikey && velocity>=r.lovel && velocity<=r.hivel) {
                    hit=true;break;
                }
            }
        }
        if(bank[ch].msb==0 && !yamaha && (hit || song))return key;
        return voices::drumKey(bank[ch].msb,programs[ch],key,hit);
    }
    // Track -1 is the arranger. Several source hits can share one GM key.
    // Release by the original note, even after a kit change.
    void playNote(int track,int ch,int key,int velocity) {
        auto* f=synth.get();
        if(!f)return;
        // A repeated key only replaces its own track's note. Preserve notes
        // of the same pitch on the same channel in other tracks.
        for(int i=0;i<f->voiceNum;++i) {
            auto& v=f->voices[i];
            if(owner[i]!=track || v.playingPreset<0 || v.playingChannel!=ch ||
               sourceKey[i]!=key || v.heldSustain || v.ampenv.segment>=TSF_SEGMENT_RELEASE)continue;
            if(f->channels->channels[ch].sustain)v.heldSustain=1;
            else tsf_voice_end(f,&v);
        }
        if(!velocity)return;
        const auto index=f->voicePlayIndex;
        // Select a sample for this note only. Never replace the channel's
        // program: two tracks may even play the same key on the same channel.
        // MIDI pan, expression and pitch wheel still follow the source channel.
        const int chosen=track<0?-1:trackPreset[track];
        const bool forced=chosen>=0 && (f->presets[chosen].bank==128)==drums(ch);
        const int preset=forced?chosen:tsf_channel_get_preset_index(f,ch);
        if(!forced && unavailable[ch])return;
        const int local=localKey(ch,preset,key,velocity);
        f->channels->activeChannel=ch;
        tsf_note_on(f,preset,local,velocity/127.f);
        for(int i=0;i<f->voiceNum;++i) {
            const auto& v=f->voices[i];
            if(v.playingPreset>=0 && v.playIndex==index) {
                owner[i]=track;sourceKey[i]=key;
                voiceGain[i]=track<0?1.f:trackGain[track];
            }
        }
    }
    static constexpr int quantum=64;
    void renderSong(float* dst,int frames) {
        auto* f=synth.get();
        for(int i=0;i<f->voiceNum;++i) {
            auto& v=f->voices[i];
            if(v.playingPreset<0)continue;
            const float target=trackGain[owner[i]];
            auto& gain=voiceGain[i];
            if(gain==target) {
                // Multiply the stereo factors temporarily so that muted voices
                // still advance and can be heard immediately on unmute.
                auto l=v.panFactorLeft,r=v.panFactorRight;
                v.panFactorLeft*=gain;v.panFactorRight*=gain;
                tsf_voice_render(f,&v,dst,frames);
                v.panFactorLeft=l;v.panFactorRight=r;
            } else {
                float tmp[2*quantum]{};
                tsf_voice_render(f,&v,tmp,frames);
                float step=250.f/rate; // full travel in 4 ms to avoid clicks
                for(int j=0;j<frames;++j) {
                    gain+=std::clamp(target-gain,-step,step);
                    dst[j]+=tmp[j]*gain;dst[j+frames]+=tmp[j+frames]*gain;
                }
            }
        }
    }
    int mapped[128]{}; // 1-based output pitch per held melody key


    Arranger makeCore() {
        Arranger next(sracore_create(),&sracore_destroy);
        if (!next) return next;
        SraCallbacks cb{};
        cb.userdata=this;
        cb.on_timer=[](SraCore* core,void* data) {
            const auto& self=*static_cast<Impl*>(data);
            sracore_set_now_usec(core,long((self.frame%self.rate)*1000000/self.rate));
        };
        cb.on_error=[](SraCore*,int,void*) {};
        sracore_set_callbacks(next.get(),&cb);
        sracore_set_channel(next.get(),0,24);
        sracore_set_split_point(next.get(),splitPoint);
        if (sracore_init(next.get())) next.reset();
        return next;
    }
    Impl() {
        space.prepare(rate);
        std::fill_n(cc7,16,127);
        std::fill_n(expression,16,127);
        sra=makeCore();
        drain();
    }
    SraStatus snapshot() const {
        SraStatus result{};
        if (sra) sracore_get_status(sra.get(),&result);
        result.sync_start=sync;
        result.melody_patch=gm;
        return result;
    }
    static int part(int ch) {
        if (!ch) return 4;
        if (ch==8 || ch==9) return 1;
        return ch<=2?2:3;
    }
    void volume(int ch) {
        if (!synth) return;
        float v=float(cc7[ch]*expression[ch])/(127.f*127.f);
        tsf_channel_set_volume(synth.get(),ch,v*v*(song?1.f:gain[part(ch)]));
    }
    bool unavailable[16]{};
    void applyProgram(int ch) {
        auto* f=synth.get();
        if(!f)return;
        const int n=programs[ch];
        auto find=[&](int b,int pc) {
            const int i=tsf_get_presetindex(f,b,pc);
            return i>=0 && f->presets[i].regionNum?i:-1;
        };
        int chosen=-1;
        if(drums(ch)) {
            chosen=find(128,voices::kit(bank[ch].msb,n));
            if(chosen<0)chosen=find(128,0);
        } else {
            // Never confuse GS variation 8 with Yamaha MegaVoice 8,
            // or melodic CC0=1/CC32=0 with the SoundFont percussion bank.
            const int raw=bank[ch].number();
            const int mapped=voices::melodic(bank[ch],n,yamaha,!song && ch==1);
            if(raw!=128 && !(yamaha && (bank[ch].msb==8 || bank[ch].msb==11)))
                chosen=find(raw,n);
            if(chosen<0 && bank[ch].msb==121 && bank[ch].lsb>0)chosen=find(bank[ch].lsb,n);
            if(chosen<0)chosen=find(0,mapped);
            if(chosen<0)chosen=find(0,mapped&~7);
            if(chosen<0)chosen=synth.get_deleter().bank->fallback;
            if(f->presets[chosen].bank==128)chosen=-1;
        }
        unavailable[ch]=chosen<0;
        if(chosen>=0)tsf_channel_set_presetindex(f,ch,chosen);
    }
    void program(int ch,int n) {
        programs[ch]=n;
        bank[ch]=pending[ch];
        applyProgram(ch);
    }
    void send(int status,int a=0,int b=0) {
        a&=127; b&=127;
        const int ch=status&15;
        // A repeated note replaces its predecessor in SRA. Send a matching
        // release to external gear, which may otherwise stack note-ons.
        // The newly imported SFF sub-rhythm is local. A generic external
        // GM device would play channel 9 as a pitched instrument.
        const bool forward=sink && !(yamaha && !song && ch==8 && status<0xf0);
        if (forward && (status&240)==0x90 && b && played[ch][a])
            sink(context,0x80|ch,a,0);
        if (forward) sink(context,status,a,b);
        auto* f=synth.get();
        switch(status&240) {
        case 0x90:
            if (b) {
                playNote(-1,ch,a,b);
                played[ch][a]=true;
                break;
            }
            [[fallthrough]];
        case 0x80:
            played[ch][a]=false;
            playNote(-1,ch,a,0);
            break;
        case 0xb0:
            if (a==0 || a==32) { pending[ch].control(a,b);break; }
            if (a==7 || a==11) {
                (a==7?cc7[ch]:expression[ch])=b;
                volume(ch);
                break;
            }
            if (a==120 || a==123) {
                std::fill_n(played[ch],128,false);
                if (!ch) std::fill_n(mapped,128,0);
            }
            if (f) tsf_channel_midi_control(f,ch,a,b);
            if (a==121) { cc7[ch]=expression[ch]=127; volume(ch); }
            break;
        case 0xc0: program(ch,a); break;
        case 0xe0: if (f) tsf_channel_set_pitchwheel(f,ch,a+128*b); break;
        }
    }
    void select(Chord c) {
        if (!sra || !c) return;
        selected=c;
        sracore_set_chord(sra.get(),c.root,c.bass<0?c.root:c.bass,ChordTypeId(c.type));
    }
    void drain() {
        if (!sra) return;
        SRABYTE msg[3]{};
        int n;
        while ((n=sracore_drain_output(sra.get(),msg))>0) {
            if (msg[0]==0xf8) {
                ++clock;
                select(recorder.tick());
            }
            send(msg[0],n>1?msg[1]:0,n>2?msg[2]:0);
        }
    }
    void start() {
        if (!sra || running || !sracore_command(sra.get(),SRA_CMD_START)) return;
        running=true;
        sync=false;
        clock=0;
        select(selected);
    }
    void release(int ch) {
        send(0xb0|ch,64,0);
        send(0xb0|ch,123,0);
        // Some GM drum presets have 25–40 second release envelopes.
        // CC120 gives TSF a short ramp and also silences hardware tails.
        send(0xb0|ch,120,0);
    }
    void releasePart(int group) {
        for (int ch=1;ch<16;++ch) if (part(ch)==group) release(ch);
    }
    void stop() {
        if (sra && running) sracore_command(sra.get(),SRA_CMD_STOP);
        running=sync=false;
        hand={};
        clock=0;
        recorder.reset();
        drain();
        for(int ch=1;ch<16;++ch) release(ch);
    }
    void accept(Chord c) {
        if (!c || !sra) return;
        if (!running && (sync || recorder.info().mode==1)) start();
        if (recorder.input(c,clock)) select(c);
        drain();
    }
    void advance(int frames) {
        if (hand.remaining>0 && (hand.remaining-=frames)<=0) {
            accept(hand.pending);
            hand.pending={};
        }
        if (sra) {
            int guard=2048;
            do { sracore_step(sra.get()); } while (--guard && !sracore_is_ahead(sra.get()));
            drain();
            if (running && !snapshot().playing) stop();
        }
        frame+=frames;
    }
};

Engine::Engine():p(std::make_unique<Impl>()) {}
Engine::~Engine()=default;

bool Engine::loadFont(const void* bytes,std::size_t length,const std::string& assetID) {
    auto next=loadSynth(bytes,length,assetID);
    if (!next || !tsf_set_max_voices(next.get(),Impl::maxVoices) || !tsf_channel_set_presetindex(next.get(),15,0))
        return false;
    tsf_set_output(next.get(),TSF_STEREO_UNWEAVED,p->rate,-4.f);
    p->synth=std::move(next);
    if(p->song)std::fill_n(p->trackPreset,maxSongTracks,-1);
    for(int ch=0;ch<16;++ch) {
        p->applyProgram(ch);
        p->volume(ch);
    }
    return true;
}
bool Engine::loadStyle(const void* bytes,std::size_t length) {
    if (!bytes || length<8 || length>8u*1024*1024) return false;
    const auto* d=static_cast<const unsigned char*>(bytes);
    if (std::memcmp(d,"MThd",4) && std::memcmp(d,"G8",2) && std::memcmp(d,"EV",2)) return false;
    auto candidate=p->makeCore();
    if (!candidate || !sracore_load_style_memory(candidate.get(),bytes,length,SRA_SRC_AUTO)) return false;
    if (p->running) p->stop();
    if (p->snapshot().style_loaded) p->release(0);
    p->sra=std::move(candidate);
    constexpr char casm[]="CASM";
    p->yamaha=std::search(d,d+length,casm,casm+4)!=d+length;
    for(int ch=0;ch<16;++ch) {
        p->pending[ch]={};
        p->program(ch,0);
    }
    p->clock=0;
    p->hand={};
    p->recorder.reset();
    p->sync=false;
    sracore_command(p->sra.get(),SRA_CMD_MAIN_A);
    p->select(p->selected);
    p->drain();
    patch(p->gm);
    return true;
}
void Engine::prepare(double rate) {
    if (!(rate>=8000 && rate<=192000)) rate=48000;
    const auto n=static_cast<int>(std::lround(rate));
    if (p->rate!=n) {
        p->frame=(p->frame*n)/p->rate;
        p->rate=n;
        p->space.prepare(n);
    }
    if (p->synth) tsf_set_output(p->synth.get(),TSF_STEREO_UNWEAVED,n,-4.f);
}
void Engine::render(float* left,float* right,int frames) {
    constexpr int quantum=Impl::quantum;
    while(frames>0) {
        const int n=std::min(quantum,frames);
        if(!p->song) p->advance(n);
        float block[quantum*2]{};
        if(p->song && p->synth) p->renderSong(block,n);
        else if (p->synth) tsf_render_float(p->synth.get(),block,n,0);
        for(int i=0;i<n;++i) {
            float a=block[i], b=block[i+n];
            if (!std::isfinite(a) || !std::isfinite(b)) a=b=0;
            p->space.process(a,b);
            if(p->song) {
                const float click=p->click.next(p->rate);
                a+=click;b+=click;
            }
            p->smooth+=.005f*(p->gain[0]-p->smooth);
            auto limit=[this](float x) {
                x*=p->smooth;
                if (std::abs(x)<.8f) return x;
                return std::copysign(.8f+.2f*std::tanh((std::abs(x)-.8f)*5.f),x);
            };
            if (left) left[i]=limit(a);
            if (right) right[i]=limit(b);
        }
        frames-=n;
        if (left) left+=n;
        if (right) right+=n;
    }
}
bool Engine::songDrums(int ch) const {
    return ch>=0 && ch<16 && p->drums(ch);
}
int Engine::songProgram(int ch) const {
    if(ch<0 || ch>=16 || !p->synth || p->unavailable[ch])return 0;
    return p->synth->presets[tsf_channel_get_preset_index(p->synth.get(),ch)].preset;
}
void Engine::resetSong(bool xg) {
    p->yamaha=xg;
    std::fill_n(p->pending,16,voices::Bank{});
    if(!p->song) {
        std::fill_n(p->trackGain,maxSongTracks,1.f);
        std::fill_n(p->trackPreset,maxSongTracks,-1);
        p->click.build();
    }
    p->click.index=Impl::WoodBlock::samples;
    p->song=true;
    auto* f=p->synth.get();
    if(!f) return;
    for(int i=0;i<f->voiceNum;++i) f->voices[i].playingPreset=-1;
    p->space.reset();
    for(int ch=0;ch<16;++ch) {
        std::fill_n(p->played[ch],128,false);
        p->send(0xb0|ch,64,0);
        p->send(0xb0|ch,121,0);
        p->send(0xe0|ch,0,64);
        p->program(ch,0);
    }
}
void Engine::setClickGain(float gain) {
    if(!std::isfinite(gain))return;
    p->click.level=std::clamp(gain,0.f,1.f);
    if(!p->click.level)p->click.index=Impl::WoodBlock::samples;
}
void Engine::woodblock(bool accent) {
    if(!p->song || !p->click.level)return;
    p->click.index=0;p->click.hit=accent?1.f:.77f;
    p->click.stride=accent?1.21:1.;
}
std::vector<Engine::Instrument> Engine::instruments() const {
    std::vector<Instrument> list;
    auto* f=p->synth.get();
    if(f)for(int i=0;i<f->presetNum;++i) {
        auto& patch=f->presets[i];
        if(patch.regionNum && patch.preset<128)
            list.push_back({int(patch.bank)*128+int(patch.preset),patch.presetName});
    }
    return list;
}
bool Engine::setInstrument(int track,int key) {
    if(!p->song || track<0 || track>=maxSongTracks)return false;
    if(key==-1) {p->trackPreset[track]=-1;return true;}
    auto* f=p->synth.get();
    if(!f || key<0 || key>0x7fffff)return false;
    int preset=tsf_get_presetindex(f,key/128,key%128);
    if(preset<0 || !f->presets[preset].regionNum)return false;
    p->trackPreset[track]=preset;
    return true;
}
void Engine::setTrackGain(int track,float gain) {
    if(track>=0 && track<maxSongTracks && std::isfinite(gain))
        p->trackGain[track]=std::clamp(gain,0.f,1.f);
}
void Engine::songEvent(int status,int a,int b,int track) {
    if(!p->song || status<0x80 || status>=0xf0)return;
    if(status<0xa0 && track>=0 && track<maxSongTracks)
        p->playNote(track,status&15,a&127,status>=0x90?(b&127):0);
    else p->send(status,a,b);
}
void Engine::command(int id) {
    if (!p->sra || id<0 || id>=SRA_CMD_COUNT) return;
    auto cmd=[this](int c){sracore_command(p->sra.get(),SraCommand(c));};
    switch(id) {
    case SRA_CMD_START: if (p->running) p->stop(); else p->start(); break;
    case SRA_CMD_STOP: p->stop(); break;
    case SRA_CMD_SYNC_START:
        if (p->running) {
            cmd(id);
            p->selected={};
            p->hand={};
            p->recorder.reset();
            p->drain();
            p->releasePart(2);
            p->releasePart(3);
        }
        else p->sync=!p->sync;
        break;
    case SRA_CMD_TOGGLE_ACC: cmd(id); if (!status().part_acc) p->releasePart(3); break;
    case SRA_CMD_TOGGLE_ACCBASS: cmd(id); if (!status().part_acc_bass) p->release(1); break;
    case SRA_CMD_TOGGLE_MBASS: cmd(id); if (!status().part_mbass) p->release(2); break;
    case SRA_CMD_TOGGLE_DRUM: cmd(id); if (!status().part_drum) p->releasePart(1); break;
    case SRA_CMD_RESET: panic(); cmd(id); break;
    case SRA_CMD_PATCH_UP: patch(p->gm+1); break;
    case SRA_CMD_PATCH_DOWN: patch(p->gm-1); break;
    case SRA_CMD_FILL_A: case SRA_CMD_FILL_B: case SRA_CMD_FILL_C: case SRA_CMD_FILL_D: {
        cmd(SRA_CMD_MAIN_A+id-SRA_CMD_FILL_A);
        if (!p->running) break;
        const bool flip=status().fill_switch;
        if (flip) cmd(SRA_CMD_TOGGLE_FILL_SWITCH);
        cmd(id);
        if (flip) cmd(SRA_CMD_TOGGLE_FILL_SWITCH);
        break;
    }
    case SRA_CMD_TOGGLE_ON_BASS: cmd(id); p->select(p->selected); break;
    default: cmd(id); break;
    }
    p->drain();
}
void Engine::tempo(int bpm) {
    if (p->sra) sracore_set_tempo(p->sra.get(),std::clamp(bpm,20,250));
}
void Engine::chord(int root,int type,int bass) {
    if (type<0 || type>=CHORD_COUNT) return;
    p->accept({(root%12+12)%12,type,bass<0?-1:bass%12});
}
void Engine::midi(int s,int a,int b) {
    if (a<0 || a>127 || b<0 || b>127) return;
    int kind=s&240;
    if (s==0xfa || s==0xfb) { p->start(); p->drain(); return; }
    if (s==0xfc) { command(SRA_CMD_STOP); return; }
    if (kind==0x90 || kind==0x80) {
        if (a<p->splitPoint) {
            p->hand.note(s&15,a,kind==0x90 && b,p->rate);
            return;
        }
        solo(a,kind==0x80?0:b);
        return;
    } else if (kind==0xc0) { patch(a); return; }
    else if (kind==0xb0 && (a==120 || a==123)) p->hand={};
    else if (kind!=0xb0 && kind!=0xe0) return;
    p->send(kind,a,b);
}
void Engine::solo(int note,int velocity) {
    if (note<0 || note>127 || velocity<0 || velocity>127) return;
    auto& mapped=p->mapped[note];
    if (mapped) p->send(0x80,mapped-1,0);
    mapped=0;
    if (!velocity) return;
    const auto st=status();
    const int pitch=note+st.transpose+st.octave_offset;
    if (pitch<0 || pitch>127) return;
    mapped=pitch+1;
    p->send(0x90,pitch,velocity);
}
void Engine::setMidiOut(MidiOut sink,void* context) {p->sink=sink; p->context=context;}
void Engine::split(int n) {
    n=std::clamp(n,0,127);
    if(n==p->splitPoint) return;
    p->hand={};
    p->splitPoint=n;
    p->release(0);
    if(p->sra) sracore_set_split_point(p->sra.get(),n);
    p->select(p->selected);
    p->drain();
}
void Engine::mix(int part,float gain) {
    if(part<0 || part>4 || !std::isfinite(gain)) return;
    p->gain[part]=std::clamp(gain,0.f,2.f);
    if(part) for (int c=0;c<16;++c) if(Impl::part(c)==part) p->volume(c);
}
void Engine::effects(float reverb,float chorus) {
    if(std::isfinite(reverb)) p->space.room=std::clamp(reverb,0.f,1.f);
    if(std::isfinite(chorus)) p->space.chorus=std::clamp(chorus,0.f,1.f);
}
SraStatus Engine::status() const { return p->snapshot(); }
void Engine::panic() {
    p->stop();
    p->release(0);
    if(p->synth) for(int i=0;i<p->synth->voiceNum;++i)
        p->synth->voices[i].playingPreset=-1;
    p->space.reset();
}
void Engine::patch(int gmProgram) {
    p->gm=std::clamp(gmProgram,0,127);
    p->send(0xc0,p->gm);
}
void Engine::loop(int bars) {
    if (bars==0) { p->recorder.reset(); return; }
    if (bars==-2) { p->select(p->recorder.finish()); p->drain(); return; }
    if (bars< -1 || bars>64 || p->recorder.info().mode>1) return;
    const auto st=status();
    if (!st.style_loaded || st.note_value<1) return;
    p->sync=false;
    p->recorder.arm(bars,96*st.beats_per_bar/st.note_value);
    if (bars==-1 && st.playing && st.chord_active && p->selected)
        p->recorder.input(p->selected,p->clock);
}
LoopInfo Engine::loopInfo() const { return p->recorder.info(); }
} // namespace jam
