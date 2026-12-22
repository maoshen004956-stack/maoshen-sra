// SPDX-License-Identifier: AGPL-3.0-only
// macOS fallback for legacy SMF encodings. Never touch the source volume.
#include <AudioToolbox/AudioToolbox.h>
#include <vector>
#include <cstdio>
int main(){
    unsigned char b[4];
    while(fread(b,1,4,stdin)==4) {
        size_t n=(size_t(b[0])<<24)+(b[1]<<16)+(b[2]<<8)+b[3];
        if(n>32000000)return 1;
        std::vector<UInt8> data(n);
        if(fread(data.data(),1,n,stdin)!=n)return 1;
        auto in=CFDataCreate(nullptr,data.data(),n);
        MusicSequence seq=nullptr;CFDataRef out=nullptr;
        if(NewMusicSequence(&seq)==noErr && MusicSequenceFileLoadData(seq,in,kMusicSequenceFile_MIDIType,0)==noErr)
            MusicSequenceFileCreateData(seq,kMusicSequenceFile_MIDIType,0,480,&out);
        unsigned size=out?CFDataGetLength(out):0;
        unsigned len=CFSwapInt32HostToBig(size);
        fwrite(&len,4,1,stdout);
        if(out){fwrite(CFDataGetBytePtr(out),1,size,stdout);CFRelease(out);}
        fflush(stdout);
        CFRelease(in);if(seq)DisposeMusicSequence(seq);
    }
}
