// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include "StudioParts.h"
#include <cstddef>
#include <memory>
#include <string>
#include <vector>
extern "C" {
#include "../Vendor/libsracore/sracore.h"
}

namespace jam {

struct LoopInfo {
    int mode=0, bars=0, bar=0; // 0 off, 1 armed, 2 recording, 3 playback
    float progress=0;
};

// Single-owner API. Serialize all access; load outside the audio callback.
// Buffer ownership remains with the caller; no references survive a load.
class Engine {
public:
    using MidiOut = void (*)(void* context, int status, int data1, int data2);
    Engine();
    ~Engine();
    Engine(const Engine&) = delete;
    Engine& operator=(const Engine&) = delete;

    // Only pass a cache ID for immutable bundled assets.
    bool loadFont(const void*, std::size_t, const std::string& assetID = {});
    bool loadStyle(const void*, std::size_t);
    bool loadStudio(const std::string& folder,bool forSong=false);
    void setStudioMask(int mask); // studioParts::Part bits
    void prepare(double rate);
    void render(float* left, float* right, int frames);
    void resetSong();
    void setClickGain(float gain);
    void woodblock(bool accent);
    static constexpr int maxSongTracks=512;
    void songEvent(int status,int a,int b,int track=0);
    void setTrackGain(int track,float gain);
    // Bank and program, never a soundfont-specific array offset, are persisted.
    struct Instrument { int key; std::string name; };
    std::vector<Instrument> instruments() const;
    bool setInstrument(int track,int key); // -1 follows the file's program changes
    void command(int id);
    void tempo(int bpm);
    void chord(int root, int type, int bass=-1); // types 22..26 = 7b9 7#9 13 7#11 7b13
    void midi(int status, int data1, int data2);
    void solo(int note, int velocity); // on-screen melody keyboard, bypass split
    void setMidiOut(MidiOut callback, void* context);
    void split(int note);
    void mix(int part, float gain); // 0 master, 1 drums, 2 bass, 3 backing, 4 solo
    void effects(float reverb, float chorus);
    SraStatus status() const;
    void panic();
    void patch(int gmProgram);
    void loop(int bars); // 1..64 fixed, -1 manual, -2 close manual, 0 disable
    LoopInfo loopInfo() const;

private:
    struct Impl;
    std::unique_ptr<Impl> p;
};

} // namespace jam
