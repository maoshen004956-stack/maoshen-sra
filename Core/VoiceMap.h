// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

namespace jam::voices {
// Numbers here and in the MIDI stream start at zero. Yamaha Genos Data
// List, Voice List / MegaVoice Map, plus Genos2 style part labels.
struct Bank {
    int msb=0, lsb=-1;
    void control(int cc,int value) {
        if(cc==0)msb=value;
        if(cc==32)lsb=value;
    }
    int number() const { return lsb<0 ? msb : msb*128+lsb; }
};
inline bool drums(int ch,int msb,bool song) {
    if(msb==126 || msb==127 || msb==120)return true;
    if(song)return ch==9 && msb!=121;
    return ch==9 || (ch==8 && msb==0);
}
inline int kit(int msb,int pc) {
    if(msb==126)return 0; // percussion, never the GM kit with the same number
    if(msb!=127)return pc;
    switch(pc) {
        case 17: case 87: case 88: case 90:return 16;
        case 27: case 56: case 57: case 60: case 61: case 66: case 67:
        case 68: case 69: case 70: case 71: case 83:
        case 114: case 115: case 116: case 117:return 24;
        case 58: case 59:return 25;
        case 41: case 75: case 76:return 40;
        case 78:return 32;
        case 73: case 74: case 77: case 81: case 82:return 0;
        default:return pc;
    }
}
inline int melodic(Bank bank,int pc,bool yamaha,bool bass=false) {
    if(!yamaha)return pc;
    if(bank.msb==11) { // Genos2 FM parts have their own program order
        if(bass)return 38;
        if(pc<=3 || pc==7 || pc==8 || pc==11)return 5;
        if(pc==4 || pc==20)return 16;
        if(pc==35 || pc==46)return 12;
        if(pc==48 || pc>=96)return 89;
        if(pc==50 || pc==56 || pc==57 || pc==88)return 98;
        if(pc==55 || pc==64 || pc==65 || pc==79 || pc==91)return 62;
        return 81;
    }
    if(bank.msb!=8)return pc;
    const int l=bank.lsb;
    if(pc<=8) {
        constexpr int guitars[]={24,25,25,27,29,30,26,27,24};
        return guitars[pc];
    }
    if(pc==12 || pc==13)return 24;
    if(pc==20 && l>=32)return 7; // Clavi, not slap bass
    if(pc>=14 && pc<=23) {
        constexpr int basses[]={32,32,32,33,34,35,36,33,36,37};
        if(pc==17 && (l==5 || l==9 || l==39))return 36;
        if(pc==17 && (l==7 || l==8 || l==10 || l==11))return 34;
        if(pc==21 && l>=4 && l<=10)return 34;
        return basses[pc-14];
    }
    switch(pc) {
        case 29: case 30: case 113:return 16;
        case 39: case 40: case 51: case 54:return 52;
        case 43: case 44:return 40;
        case 45:return 41;
        case 46: case 50:return 42;
        case 47:return 43;
        case 48: case 49:return 48;
        case 55:return l>=32?53:61;
        case 56:return 61;
        case 62: case 64: case 65:return 56;
        case 72:return 60;
        case 73:return l>=64?57:73;
        case 74:return 73;
        case 80: case 82:return 66;
        case 81:return 67;
        case 83:return 65;
        case 84:return 64;
        case 92:return 71;
        case 104:return 22;
        case 108:return 109;
        case 109:return 40;
        case 112:return 6;
        case 114:return 114;
        case 120:if(l>=32)return 10;break;
        case 122:return 80;
    }
    return (pc>=100 && pc<=107) || pc==110 || pc==115 || pc==120 || pc==125 ? 53 : pc;
}
}
