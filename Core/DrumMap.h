// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

namespace jam {
// MIDI program numbers are zero based. Yamaha Genos Data List, Drum/SFX Kit List.
// Some converted styles retain the program but omit CC0. Leave unrecognised
// effects and loop triggers alone rather than turning them into drum hits.
inline int drumKey(int bank,int kit,int note,bool native) {
    if(bank==126) {
        if(note<13 || note>34)return note;
        constexpr int latin[]={64,62,60,75,77,39,19,39,75,62,62,63,62,63,62,62,64,64,64,62,64,62};
        constexpr int afro[]={64,62,63,62,64,63,62,64,62,64,62,64,62,62,63,62,63,62,61,61,61,60};
        if(kit==43||kit==44||kit==46)return latin[note-13];
        if(kit==42||kit==45||kit==119)return afro[note-13];
        return note;
    }
    if(bank!=0&&bank!=127)return note;
    const bool revo=kit==17||kit==73||kit==74||(kit>=76&&kit<=78)||kit==81||kit==82;
    if(revo && note>=13 && note<=22) {
        constexpr int hats[]={42,42,42,42,42,46,46,46,44,46};
        return hats[note-13];
    }
    if(kit==76 && note>=23 && note<=31)return 38; // jazz brush strokes
    if(kit==72 && note!=24 && note<33)return note;
    if(kit>=68&&kit<=72 && note>=13 && note<=34) {
        if(note==13||note==14||note==24||note==33)return 36;
        if(note==22 && kit==68)return 56;
        if(note>=16 && note<=18 && kit==69)return 38;
        if(note<25)return note; // electronic FX
        if(note==26||note==32||note==34)return kit==69?38:39;
        return 38;
    }
    if((kit==66||kit==67)&&note>=13&&note<=18)return note%2?42:46;
    if(note>=25&&note<=34 && (revo||bank==127||!native)) {
        constexpr int extra[]={38,38,40,38,38,75,38,37,35,40};
        return revo&&note==30?38:extra[note-25];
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
