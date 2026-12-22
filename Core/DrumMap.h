// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

namespace jam::voices {
// Approximate Yamaha percussion with GM equivalents. In these kits even
// notes inside 35..81 are NOT standard GM hits (e.g. 36 is a bongo).
inline int percussion(int kit,int n) {
    if(kit==50) { // Cinematic percussion
        if(n<8)return 52;
        if(n<24)return n==10?51:49;
        if(n<28)return 56;
        if(n<33)return 41;
        if(n<41)return 36;
        if(n<51) {
            constexpr int toms[]={41,43,45,47,48,41,43,45,47,50};
            return toms[n-41];
        }
        if(n<75)return n<71 && (n-51)%5==4?37:38;
        if(n<77)return 39;
        if(n<89)return n==78?76:77;
        if(n<93)return n==89?60:n==90?61:n==91?63:64;
        if(n<101)return n==94?80:81;
        if(n<110)return 54;
        if(n<112)return 75;
        if(n<115)return 56;
        if(n==115)return 79;
        if(n>=117 && n<=119)return 70;
        return n;
    }
    if(kit==43 || kit==44 || kit==46 || kit==40) {
        if(n<13 || n>84 || (kit==40 && n<22))return n;
        constexpr int latin[72]={
            64,62,60,75,77,39,19,39,75,62,62,63,62,63,62,62,64,64,64,62,64,62,
            64,60,60,60,60,60,60,61,61,61,61,61,61,66,49,50,51,52,66,65,
            39,39,39,39,65,56,56,56,56,73,74,73,74,54,54,54,54,70,70,69,
            78,79,56,56,69,69,80,81,83,81};
        return latin[n-13];
    }
    if(kit==42 || kit==45 || kit==119) {
        constexpr int hand[]={64,62,63,62,64,63,62,64,62,64,62,64,62,62,63,62,63,62,61,61,61,60};
        if(n>=13 && n<=34)return hand[n-13];
        if(n>=35 && n<=40)return 60;
        if(n<41 || n==49 || n>91)return n;
        if(n>=90)return 81;
        if(kit==42) {
            if(n<=54)return 56;
            if(n<=61)return n==58?65:66;
            if(n<=63)return 65;
            if(n<=66)return n==64?76:75;
            if(n<=76)return n<=70?70:69;
            if(n<=83)return n==79 || n==83?74:73;
            return 39;
        }
        if(n>=86)return n<=87?81:80;
        if(kit==119) {
            if(n<=48)return n<=43?68:n<=46?67:69;
            if(n<=67)return 54;
            return n<=82?70:73;
        }
        if(n<=44)return 56;
        if(n<=48)return n==46?76:75;
        if(n<=52)return n==50?76:77;
        if(n<=57)return 54;
        if(n<=63)return 39;
        if(n<=65)return 69;
        return n<=79?70:64;
    }
    return n;
}
inline int drumKey(int bank,int kit,int note,bool native) {
    if(bank==126)return percussion(kit,note);
    if(bank!=0 && bank!=127)return note;
    if((kit==81 || kit==82) && note>=4 && note<=12)return 36;
    if(kit==83) { // Punchy EDM: ignore slice triggers, keep individual hits
        if(note<14)return note;
        if(note<35) {
            constexpr int hits[]={36,42,38,36,42,38,39,40,41,43,36,38,40,45,47,48,50,38,40,36,38};
            return hits[note-14];
        }
        if(note==50 || (note>=58 && note<=62) || (note>=66 && note<=68) ||
           (note>=71 && note<=75) || (note>=90 && note<=93) || (note>=98 && note<=102))return 38;
        if(note>=63 && note<=65)return 39;
        if(note>=76 && note<=82)return 42;
        if(note==83)return 70;
        if(note>=84 && note<=89)return 37;
        if(note==94 || note==95)return 39;
        if(note==96 || note==97)return note==96?38:37;
        if(note>=103 && note<=113)return 36;
        if(note>=114 && note<=116)return 45;
        return note;
    }
    const bool revo=kit==17 || kit==73 || kit==74 || (kit>=76 && kit<=78) || kit==81 || kit==82;
    if(revo && note>=13 && note<=22) {
        constexpr int hats[]={42,42,42,42,42,46,46,46,44,46};
        return hats[note-13];
    }
    if(kit==76) {
        if(note>=23 && note<=31)return 38;
        if(note>=60 && note<=70)return 38;
        if(note>=71 && note<=91) {
            constexpr int brush[]={36,36,37,38,39,40,41,42,43,46,45,46,47,48,49,50,51,52,53,70,55};
            return brush[note-71];
        }
    }
    if(kit==72) {
        if(note==88)return 36;
        if(note==89 || note==91)return 42;
        if(note==87 || note==90)return 38;
        if(note!=24 && note<33)return note;
    }
    if(kit>=68 && kit<=72 && note>=13 && note<=34) {
        if(note==13 || note==14 || note==24 || note==33)return 36;
        if(note==22 && kit==68)return 56;
        if(note>=16 && note<=18 && kit==69)return 38;
        if(note<25)return note;
        if(note==26 || note==32 || note==34)return kit==69?38:39;
        return 38;
    }
    if((kit==66 || kit==67) && note>=13 && note<=18)return note%2?42:46;
    if(note>=25 && note<=34 && (revo || bank==127 || !native)) {
        constexpr int extra[]={38,38,40,38,38,75,38,37,35,40};
        return revo && note==30?38:extra[note-25];
    }
    if(!native && note>=13 && note<=24) {
        constexpr int xg[]={41,43,76,39,73,74,39,37,76,81,77,76};
        return xg[note-13];
    }
    if(!native && note>=82 && note<=87) {
        constexpr int upper[]={70,54,81,75,41,43};
        return upper[note-82];
    }
    return note;
}
}
