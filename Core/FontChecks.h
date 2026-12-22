// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <array>
#include <cstring>
#include <cstdint>
#include <cstddef>

namespace jam::detail {

// The RIFF reader in TSF assumes that SF2 table offsets describe valid,
// monotonic spans. Check those spans before allocating or unpacking samples.
using Byte = unsigned char;
inline unsigned le16(const Byte* p) { return p[0] | unsigned(p[1]) << 8; }
inline unsigned le32(const Byte* p) { return le16(p) | le16(p+2) << 16; }
inline bool tag(const Byte* p, const char* s) { return !std::memcmp(p,s,4); }
struct Table {
    const char* name;
    unsigned stride;
    const Byte* data=nullptr;
    unsigned count=0;
    const Byte* row(unsigned i) const { return data+i*stride; }
    unsigned index(unsigned i, unsigned offset=0) const { return le16(row(i)+offset); }
    bool ascending(unsigned limit, unsigned offset=0) const {
        unsigned prev=0;
        for (unsigned i=0; i<count; ++i) {
            const auto idx=index(i,offset);
            if (idx<prev || idx>limit) return false;
            prev=idx;
        }
        return true;
    }
};

inline bool validFont(const void* bytes, std::size_t size) {
    auto* data=static_cast<const Byte*>(bytes);
    if (!data || size<12 || size>160u*1024*1024 || !tag(data,"RIFF") ||
        !tag(data+8,"sfbk") || le32(data+4)!=size-8) return false;
    Table pd[]={{"phdr",38},{"pbag",4},{"pgen",4},{"inst",22},{"ibag",4},
                {"igen",4},{"shdr",46},{"pmod",10},{"imod",10}};
    const Byte* smpl=nullptr;
    unsigned length=0;
    bool foundPD=false;
    for (std::size_t i=12; i<size; ) {
        if (size-i<12 || !tag(data+i,"LIST")) return false;
        const auto n=le32(data+i+4);
        if (n<4 || n>size-i-8) return false;
        const auto stop=i+8+n;
        const auto isPD=tag(data+i+8,"pdta"), isSD=tag(data+i+8,"sdta");
        if (isPD && foundPD) return false;
        foundPD|=isPD;
        if (isPD || isSD) {
            for (auto j=i+12; j<stop; ) {
                if (stop-j<8) return false;
                const auto len=le32(data+j+4);
                if (len>stop-j-8 || tag(data+j,"LIST") || tag(data+j,"RIFF")) return false;
                if (isPD) {
                    for (auto& t : pd) if (tag(data+j,t.name)) {
                        if (t.data || !len || len%t.stride) return false;
                        t.count=len/t.stride;
                        t.data=data+j+8;
                    }
                } else if (tag(data+j,"smpl")) {
                    if (smpl || len<4) return false;
                    smpl=data+j+8;
                    length=len;
                } else if (tag(data+j,"smpo")) return false;
                j+=8+len;
            }
        }
        i=stop;
    }
    if (!smpl) return false;
    for (auto& t:pd) if (!t.data || t.count>65536) return false;
    auto& [ph,pb,pg,ins,ib,ig,sh,pm,im]=pd;
    if (ph.count<2 || ph.count>4096 || sh.count<2 || ins.count<2 ||
        !ph.ascending(pb.count-1,24) || !pb.ascending(pg.count) ||
        !ins.ascending(ib.count-1,20) || !ib.ascending(ig.count)) return false;
    // Limit the amount of region expansion from shared instrument references.
    std::uint64_t work=0;
    for (unsigned i=0;i<pg.count;++i) if (pg.index(i)==41) {
        const auto ix=pg.index(i,2);
        if (ix>=ins.count-1) return false;
        const auto a=ins.index(ix,20), b=ins.index(ix+1,20);
        work+=b-a+ib.index(b)-ib.index(a);
        if (work>1000000) return false;
    }
    if (!work) return false;
    for (unsigned i=0;i<ig.count;++i)
        if (ig.index(i)==53 && ig.index(i,2)>=sh.count-1) return false;
    const bool compressed=(sh.index(0,44)&0x30)!=0;
    for (unsigned i=0;i+1<sh.count;++i) {
        const auto* h=sh.row(i);
        const auto from=le32(h+20), to=le32(h+24);
        if (!compressed && (sh.index(i,44)&0x8000)) continue; // external ROM
        if (to<from || ((sh.index(i,44)&0x30)!=0)!=compressed) return false;
        if (compressed) {
            if (to>length || to-from<4 || !tag(smpl+from,"OggS")) return false;
        } else if (to>length/2 || le32(h+32)>length/2+1) return false;
    }
    return !(sh.index(sh.count-1,44)&0x30);
}
} // namespace jam::detail
