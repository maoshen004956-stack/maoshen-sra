// SPDX-License-Identifier: AGPL-3.0-only
#include "../../Vendor/libsracore/sracore_private.h"
#include <assert.h>

int main(void) {
    SraCore* core=sracore_create();
    assert(core && sracore_init(core)==0);
    // A running-status bank change on bass and a second drum kit on the
    // same tick. Preserve both CC/PC sequences and the two-byte delta.
    const SRABYTE raw[]={0x91,36,84,0,0xb1,0,8,0,32,2,0,0xc1,17,0,
                         0x99,23,46,0,0xb9,0,127,0,0xb9,32,9,0,0xc9,76,0x81,4};
    const SRABYTE expected[]={0xb1,0,8,0,32,2,0,0xc1,17,0,0xb9,0,127,0,0xb9,32,9,0,0xc9,76,0,
                              0x91,36,84,0,0x99,23,46,0x81,4};
    assert(sizeof raw==sizeof expected);
    memcpy(core->style_buf,raw,sizeof raw);
    for(int i=0;i<2;++i) {
        sra_move_com(core,-1,sizeof raw-1);
        assert(memcmp(core->style_buf,expected,sizeof raw)==0);
    }
    sracore_destroy(core);
    puts("Style patch order and running status passed");
    return 0;
}
