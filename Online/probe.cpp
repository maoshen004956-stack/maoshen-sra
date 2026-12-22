// SPDX-License-Identifier: AGPL-3.0-only
#include "MidiSong.h"
#include <cstdio>
int main(){
    unsigned char b[4];
    while(fread(b,1,4,stdin)==4) {
        size_t n=(size_t(b[0])<<24)+(b[1]<<16)+(b[2]<<8)+b[3];
        if(n>32000000)return 1;
        std::vector<char> data(n);
        if(fread(data.data(),1,n,stdin)!=n)return 1;
        jam::MidiSong song;
        auto r=jam::MidiSong::read(data.data(),n,song);
        printf("%d\n",int(r));fflush(stdout);
    }
}
