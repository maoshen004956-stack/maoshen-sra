// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "StudioParts.h"
#include <algorithm>
#include <array>
#include <memory>
#include <string>
#ifdef MAOJAM_SFIZZ
#include <sfizz.h>
#endif

namespace jam {
// sfizz instances are single-channel. Isolate song voices by both track
// and channel. Two preloaded slots per part; overflow goes to the SoundFont.
class StudioRack {
    static constexpr int count=studioParts::count;
#ifdef MAOJAM_SFIZZ
    struct Slot {
        std::unique_ptr<sfizz_synth_t,decltype(&sfizz_free)> synth{nullptr,sfizz_free};
        int owner=-1, track=-1;
        std::array<unsigned char,128> held{}; // original key -> 1 + sampler key
        float level=0;
    };
    std::array<Slot,count*2> slots;
    static int kitKey(int note) {
        switch(note) {
            case 35:return 48; case 36:return 49;
            case 38:return 50; case 40:return 51;
            case 42:case 44:return 52;
            case 46:return 53;
            case 51:case 59:return 54; case 53:return 55;
            case 49:case 55:return 58; case 57:return 59;
            case 52:return 60;
            case 50:return 61; case 48:case 47:return 62;
            case 45:case 43:return 63; case 41:return 64;
            default:return -1;
        }
    }
#endif
public:
    bool ready=false;
    int mask=studioParts::all;
#ifdef MAOJAM_SFIZZ
    bool load(const std::string& path,int rate,bool song=false) {
        constexpr int voices[count]={32,36,18,10,18,18,12,12};
        for(int i=0;i<(song?2*count:count);++i) {
            auto& slot=slots[i];
            slot.synth.reset(sfizz_create_synth());
            auto* s=slot.synth.get();
            if(!s)return false;
            sfizz_set_sample_rate(s,float(rate));
            sfizz_set_samples_per_block(s,64);
            sfizz_set_num_voices(s,voices[i%count]);
            sfizz_set_preload_size(s,song?4096:8192);
#ifdef MAOJAM_OFFLINE_RENDER
            // Offline tests can outrun disk streaming. Never block in the app.
            sfizz_enable_freewheeling(s);
#endif
            const auto file=path+"/"+studioParts::files[i%count]+".sfz";
            if(!sfizz_load_file(s,file.c_str()) || sfizz_get_num_regions(s)<1 ||
               !sfizz_get_num_preloaded_samples(s))return false;
        }
        return ready=true;
    }
    void prepare(int rate) {
        if(ready)for(auto& t:slots)if(t.synth)sfizz_set_sample_rate(t.synth.get(),float(rate));
    }
    // Return a stable note-off destination even across a program change.
    int start(int ch,int bank,int pg,int note,int vel,int pan,int wheel,int pedal,int track=-1) {
        using namespace studioParts;
        const bool song=track>=0;
        if(!ready||!mask||(!song&&ch==0))return 0;
        int index=-1;
        if(song)index=songPart(ch,bank,pg);
        else if(ch==8||ch==9) {
            if(bank==126 || (pg>=24&&pg<=32) || (pg>=66&&pg<=72) || pg==40 || pg==76)return 0;
            index=drums;
        } else if(bank==8) {
            if(pg==17)index=bass;
            if(pg==3)index=guitar;
            if(pg==6)index=jazz;
        } else {
            index=songPart(ch,0,pg);
            if(ch<=2 && index==piano)return 0;
        }
        if(index<0 || !(mask & (1<<index)))return 0;
        const int original=note;
        if(index==drums) {
            if(note==44)vel=std::max(1,vel*3/4);
            note=kitKey(note);
            if(note<0)return 0;
        } else {
            constexpr int lo[]={0,21,35,23,35,29,35,35};
            constexpr int hi[]={0,108,86,55,86,88,86,86};
            if(note<lo[index]||note>hi[index])return 0;
        }
        int selected=-1;
        for(int i=index;i<(song?count*2:count);i+=count){
            const auto& slot=slots[i];
            if(slot.owner==ch && slot.track==track){selected=i;break;}
            if(selected<0 && slot.owner<0 && slot.synth)selected=i;
        }
        if(selected<0)return 0;
        auto& t=slots[selected];
        auto* s=t.synth.get();
        if(t.owner==-1) {
            t.owner=ch;t.track=track;
            sfizz_send_cc(s,0,10,pan);
            sfizz_send_cc(s,0,64,pedal);
            sfizz_send_pitch_wheel(s,0,wheel);
        }
        if(song)t.held[original]=static_cast<unsigned char>(note+1);
        sfizz_send_note_on(s,0,note,vel);
        return (selected+1)*128+note;
    }
    void songOff(int track,int ch,int key) {
        if(!ready)return;
        for(auto& t:slots)if(t.track==track && t.owner==ch && t.held[key]){
            sfizz_send_note_off(t.synth.get(),0,t.held[key]-1,0);
            t.held[key]=0;
        }
    }
    void end(int route) {
        sfizz_send_note_off(slots[route/128-1].synth.get(),0,route%128,0);
    }
    void control(int ch,int cc,int value) {
        if(!ready)return;
        for(auto& t:slots)if(t.owner==ch) {
            auto* s=t.synth.get();
            if(cc==120||cc==123)t.held.fill(0);
            if(cc==120) {sfizz_all_sound_off(s);t.owner=t.track=-1;t.level=0;}
            else if(cc==-1)sfizz_send_pitch_wheel(s,0,value);
            else if(cc==64||cc==10||cc==121||cc==123)sfizz_send_cc(s,0,cc,value);
        }
    }
    void render(float* output,int frames,const float* levels,const float* gains=nullptr) {
        if(!ready)return;
        constexpr float trim[count]={1.53f,2.21f,1.82f,1.02f,1.37f,1.55f,1.26f,1.1f};
        for(int i=0;i<count*2;++i) {
            auto& t=slots[i];
            if(t.owner<0)continue;
            float l[64],r[64];
            float* stereo[]={l,r};
            sfizz_render_block(t.synth.get(),stereo,2,frames);
            float goal=levels[t.owner]*trim[i%count];
            if(gains && t.track>=0)goal*=gains[t.track];
            for(int j=0;j<frames;++j) {
                t.level+=0.03f*(goal-t.level);
                output[j]+=t.level*l[j];
                output[j+frames]+=t.level*r[j];
            }
            if(t.track>=0 && sfizz_get_num_active_voices(t.synth.get())==0 &&
               std::none_of(t.held.begin(),t.held.end(),[](unsigned char k){return k!=0;})){
                t.owner=t.track=-1;t.level=0;
            }
        }
    }
#else
    bool load(const std::string&,int,bool=false){return false;}
    void prepare(int){}
    void songOff(int,int,int){}
    int start(int,int,int,int,int,int,int,int,int=-1){return 0;}
    void end(int){}
    void control(int,int,int){}
    void render(float*,int,const float*,const float* =nullptr){}
#endif
};
}
