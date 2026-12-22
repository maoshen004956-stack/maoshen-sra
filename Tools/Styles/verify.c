// SPDX-License-Identifier: AGPL-3.0-only
// Run the shipping style files through the same C arranger as the application.
#include <stdio.h>
#include <stdlib.h>
#include "sracore.h"

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "%s:%d: %s\n", source_path, __LINE__, #expr); exit(1); } } while (0)
static const char *source_path;
typedef struct {
    SraCore *engine;
    long time;
    int notes[16][128];
    int hits[16];
} Performance;

static void timer(SraCore *s, void *ptr) {
    sracore_set_now_usec(s, ((Performance *)ptr)->time % 1000000L);
}
static void report(SraCore *s, int code, void *ptr) {
    (void)s;
    (void)ptr;
    fprintf(stderr, "Arranger rejected %s (error %d)\n", source_path, code);
    exit(1);
}

static void drain(Performance *perf) {
    unsigned char msg[3];
    while (sracore_drain_output(perf->engine,msg)) {
        int kind = msg[0] & 0xf0, ch = msg[0] & 15;
        if (kind != 0x90 && kind != 0x80) continue;
        CHECK(msg[1] < 128 && msg[2] < 128);
        int active = kind == 0x90 && msg[2] > 0;
        if (active) perf->hits[ch]++;
        perf->notes[ch][msg[1]] = active;
    }
}

static void step(Performance *p, int milliseconds, int expected) {
    long end = p->time + milliseconds*1000L;
    while (p->time < end) {
        p->time += 500;
        int limit = 128;
        do { CHECK(--limit); sracore_step(p->engine); } while (!sracore_is_ahead(p->engine));
        drain(p);
    }
    SraStatus state;
    CHECK(sracore_get_status(p->engine,&state));
    if (state.active_slot != expected)
        fprintf(stderr,"Expected slot %d, got %d at %ld μs\n",expected,state.active_slot,p->time);
    CHECK(state.active_slot == expected);
    CHECK(state.playing == (expected != -1));
}
static void command(Performance *p, SraCommand cmd) {
    CHECK(sracore_command(p->engine,cmd));
}

static void play(const void *data, size_t size, int level, ChordTypeId chord) {
    Performance p = {0};
    SraCore *s = p.engine = sracore_create();
    CHECK(s);
    SraCallbacks cb = {.on_timer=timer,.on_error=report,.userdata=&p};
    sracore_set_callbacks(s,&cb);
    sracore_set_channel(s,0,24);
    CHECK(!sracore_init(s) && sracore_load_style_memory(s,data,size,SRA_SRC_AUTO));
    SraStatus state;
    CHECK(sracore_get_status(s,&state));
    for (int i=0;i<18;i++) CHECK(state.section_bars[i]);
    if (!level && chord==CHORD_X)
        printf("%s · %d BPM · %d/%d\n",source_path,state.tempo,state.beats_per_bar,state.note_value);
    CHECK(sracore_set_tempo(s,120));
    int ms = 500 * state.beats_per_bar;
    const int intro[]={0,6,12,14}, main[]={1,3,7,9}, fill[]={2,4,8,10}, end[]={5,11,13,15};
    command(&p,(SraCommand)(SRA_CMD_MAIN_A + level));
    command(&p,(SraCommand)(SRA_CMD_INTRO_ENDING_A + level));
    command(&p,SRA_CMD_START);
    sracore_set_chord(s,0,0,chord);
    step(&p,100,intro[level]);
    step(&p,ms*state.section_bars[intro[level]],main[level]);
    for(int i=0;i<16;i++) p.hits[i]=0;
    step(&p,ms-100,main[level]);
    CHECK(p.hits[1] && p.hits[4] && p.hits[9]);
    sracore_set_chord(s,5,5,chord);
    step(&p,ms,main[level]);
    sracore_set_chord(s,9,9,chord);
    step(&p,ms,main[level]);
    sracore_set_chord(s,7,7,chord);
    step(&p,ms+100,main[level]);
    command(&p,SRA_CMD_TOGGLE_FILL_SWITCH);
    command(&p,(SraCommand)(SRA_CMD_FILL_A + level));
    step(&p,100,fill[level]);
    step(&p,ms,main[level]);
    command(&p,SRA_CMD_BREAK);
    step(&p,100,17);
    step(&p,ms,main[level]);
    command(&p,(SraCommand)(SRA_CMD_INTRO_ENDING_A + level));
    step(&p,ms,end[level]);
    step(&p,ms*state.section_bars[end[level]],-1);
    for(int ch=0;ch<16;ch++)
        for(int n=0;n<128;n++)
            if(ch!=9) CHECK(!p.notes[ch][n]);
    sracore_destroy(s);
}

int main(int argc, char **argv) {
    if (argc<2) return 2;
    for (int i=1;i<argc;i++) {
        source_path=argv[i];
        FILE *f=fopen(source_path,"rb");
        CHECK(f && !fseek(f,0,SEEK_END));
        long length=ftell(f);
        CHECK(length>0 && length<1000000);
        size_t n=(size_t)length;
        rewind(f);
        unsigned char *data=malloc(n);
        CHECK(data && fread(data,1,n,f)==(size_t)n);
        fclose(f);
        for(int level=0;level<4;level++) {
            play(data,n,level,CHORD_X);
            play(data,n,level,CHORD_XM);
            play(data,n,level,CHORD_X7);
        }
        free(data);
    }
    printf("PASS · %d styles · %d performances\n",argc-1,(argc-1)*12);
    return 0;
}
