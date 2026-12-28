// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <juce_audio_devices/juce_audio_devices.h>
#include "Engine.h"
#include "MidiSong.h"
#include <array>
#include <atomic>
namespace jam {
using namespace juce;
struct Binding {
    int kind=176,number=-1,channel=-1;
    bool matches(int s,int n) const {return (s&240)==kind && n==number && (channel==-1 || channel==(s&15));}
};
struct Settings {
    int split=72, patch=0;
    float level[5]={0.78f,0.86f,0.88f,0.83f,0.94f},verb=.15f,chorus=.07f;
    std::array<Binding,12> map;
    String input, output, control;
    String audioOutput, pairDevice; // empty output follows the system
    int outputPair=0;
    Settings() {int nums[]={118,119,65,66,67,68,80,81,82,83,117,114};for(int i=0;i<12;++i)map[i].number=nums[i];}
};
struct State {SraStatus status{}; LoopInfo loop; float peak=0; uint64_t samples=0; };
struct Event { int s,n,v,control; };
template<size_t N> struct Queue {
    std::array<Event,N> data;
    std::atomic<size_t> read{0},write{0};
    bool push(Event e) {
        auto w=write.load(); if((w+1)%N==read.load())return false;
        data[w]=e;write.store((w+1)%N);return true;
    }
    bool pop(Event& e) {
        auto r=read.load(); if(r==write.load())return false;
        e=data[r]; read.store((r+1)%N);return true;
    }
};
class Player final : private AudioIODeviceCallback, private MidiInputCallback, private Thread {
public:
    Player();
    ~Player() override;
    void start();
    void selectPorts();
   #if !JUCE_IOS
    StringArray outputNames(bool rescan=false);
    String systemOutput() const;
    String activeOutput() const;
    int outputChannels() const;
    int activePair() const;
    bool selectOutput(const String& name,int pair);
    void checkOutput(bool retry=false);
   #endif
    void install(std::unique_ptr<Engine>,int bpm);
    void apply();
    void setSongPage(bool);
    void installSong(std::unique_ptr<SongDeck>,bool keepPosition,bool autoplay);
    SongStatus songStatus();
    void trackGain(int track,float gain);
    bool instrument(int track,int key);
    void clickGain(float gain);
    void controlSong(int command,double time=0);
    enum SongCommand { Toggle, Stop, Seek, Repeat, Clear, SongBpm };
    State get();
    void cmd(int id);
    void play(bool on);
    void pad(int root,int type,int bass=-1);
    void note(int key,int vel);
    void setTempo(int bpm);
    void loop(int bars);
    void panic();
    void transport(int index);
    String error,portError;
    Settings settings;
    AudioDeviceManager device;
    std::atomic<int> learn{-1}, learned{-1};
    std::atomic<bool> midiActivity{false},overrun{false};
    std::atomic<double> rate{44100};
    bool ready() const {return engine!=nullptr;}
private:
    void run() override;
    void audioDeviceIOCallbackWithContext(const float* const*,int,float* const*,int,int,const AudioIODeviceCallbackContext&) override;
    void audioDeviceAboutToStart(AudioIODevice*) override;
    void audioDeviceStopped() override;
    void handleIncomingMidiMessage(MidiInput*, const MidiMessage&) override;
    void operate(int);
    void syncSettings();
    void silenceOut();
   #if !JUCE_IOS
    bool openOutput(const String& name,int pair);
    String lastTarget;
    std::atomic<bool> switching{false};
   #endif
    std::unique_ptr<Engine> engine;
    std::unique_ptr<SongDeck> deck;
    bool songPage=false;
    std::unique_ptr<MidiInput> piano,ctrl;
    std::unique_ptr<MidiOutput> out;
    CriticalSection outLock, producer;
    SpinLock gate;
    State snapshot;
    Queue<2048> input;
    Queue<8192> output;
    std::atomic<bool> sending{false};
    std::atomic<bool> flush{false};
    std::array<Binding,12> bindings;
    bool held[12]={};
};
}
