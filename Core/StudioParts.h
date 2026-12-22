// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

namespace jam::studioParts {
// Persisted mask order. Append new parts after the original four.
enum Part { drums, piano, guitar, bass, jazz, nylon, drive, distortion, count };
constexpr int all=(1<<count)-1;
constexpr const char* files[count]={"Drums","Piano","Guitar","Bass","Jazz","Nylon","Drive","Distortion"};
// Only standard MIDI programs. Do not claim special kits or bank variations.
inline int songPart(int channel,int bank,int pg) {
    if(channel==9)return bank==128 && (pg==0 || pg==8 || pg==16 || pg==32)?drums:-1;
    if(bank!=0)return -1;
    switch(pg) {
        case 0: case 1: case 2:return piano;
        case 24:return nylon;
        case 26:return jazz;
        case 27:return guitar;
        case 29:return drive;
        case 30:return distortion;
        case 33:return bass;
        default:return -1;
    }
}
}
