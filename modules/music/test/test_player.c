/* The player with a made-up style: one beep on every beat. Are pieces, stops and pauses where they should be, to the sample? */
#include "../player.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int n, bad;
#define T(c, ...) do { n++; if (!(c)) { bad++; printf("FAIL %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static MStyle *beeps(double tempo, int16_t level, int beats)
{
    MStyle *s = calloc(1, sizeof *s); s->refs = 1; s->tempo = tempo; s->bar = 4 * MTICKS; s->np = 1; s->npat = 1; s->part = calloc(1, sizeof *s->part); s->pat = calloc(1, sizeof *s->pat);
    MPart *p = s->part; p->len = beats * MTICKS; p->valid = 1; p->nn = beats; p->n = calloc(beats, sizeof *p->n);
    for (int i = 0; i < beats; i++) p->n[i] = (MNote){ .t = i * MTICKS, .dur = 100, .vars = 1, .value = 60, .vel = 127 };
    s->pat->len = p->len; s->pat->g0 = 1; s->pat->g1 = 100; s->pat->np = 1;
    MBank *b = calloc(1, sizeof *b); b->refs = 1; b->nw = b->ni = 1; b->w = calloc(1, sizeof *b->w); b->i = calloc(1, sizeof *b->i); b->i->nr = 1; MRegion *r = b->i->r = calloc(1, sizeof *r);
    b->w->own = malloc(2000 * 2); for (int i = 0; i < 2000; i++) b->w->own[i] = level; b->w->s = b->w->own; b->w->n = 2000; b->w->rate = 44100; r->k1 = 127; r->unity = 60; r->a.eg1.sustain = 1; r->a.eg1.release = 0.001;
    s->ch[0] = (MChan){ .used = 1, .vol = 127, .pan = 64, .bank = b, .inst = b->i }; return s;
}
#define N (44100 * 30)
static int16_t out[2 * N];
static int ons(int from, int to, int *at, int max) { int k = 0; for (int i = from ? from : 0; i < to; i++) if (out[2 * i] && (!i || !out[2 * i - 2])) { if (k < max) at[k] = i; k++; } return k; }
static void run(MPlayer *p, int *pos, int frames) { while (frames > 0) { int m = frames < 441 ? frames : 441; mp_render(p, out + 2 * *pos, m); *pos += m; frames -= m; } }
int main(void)
{
    MTemplate t = { .len = 16 * MTICKS, .ncmd = 2, .cmd = { { 0, 1 }, { 8 * MTICKS, 1 } } };
    MStyle *a = beeps(120, 10000, 8), *b = beeps(120, 20000, 8), *c = beeps(100, 15000, 16); int at[64], pos = 0, k;     /* 120: a beat is 22050 frames */
    MPlayer *p = mp_new(44100, 5); mp_dry(p); enum { D = 4410 };      /* all of it sounds 0.1 s after its place */
    mp_play(p, a, &t, 999, 0, MP_BAR); run(p, &pos, 44100 * 9 + D); k = ons(0, pos, at, 64);
    T(k == 18, "18 beats in 9 s, got %d", k); for (int i = 0; i < k && i < 64; i++) T(abs(at[i] - D - i * 22050) <= 1, "beat %d at %d", i, at[i]);     /* 16 beats, then round again */
    /* another piece at the next bar: 9 s = beat 18, bar 5 starts on beat 20 = 10 s */
    int from = pos; pos -= D; memset(out + 2 * pos, 0, D * 4); mp_free(p); p = mp_new(44100, 5); mp_dry(p); pos = 0; mp_play(p, a, &t, 999, 0, MP_BAR); run(p, &pos, 44100 * 9); from = pos; mp_play(p, b, &t, 999, 0, MP_BAR); T(mp_playing(p, b), "waiting counts as playing"); run(p, &pos, 44100 * 3); k = ons(from, pos, at, 64);
    T(k >= 6 && out[2 * at[1]] == out[2 * at[0]] && abs(out[2 * at[2]]) > 1.8 * abs(out[2 * at[0]]) && abs(at[2] - 441000 - D) <= 1, "new piece on the bar: at %d", at[2]);
    from = pos; mp_play(p, a, &t, 0, 0, MP_BEAT); mp_play(p, c, &t, 0, 0, MP_BAR); mp_stop(p, MP_BAR); mp_play(p, c, &t, 0, 0, MP_NOW); run(p, &pos, D + 400); T(abs(out[2 * (from + D + 380)]) > 9000, "at once, and the last order counts");
    T(!mp_playing(p, a) && mp_playing(p, c), "only the last one"); run(p, &pos, (int)(16 * 0.6 * 44100) - D - 410); T(mp_playing(p, NULL), "still going"); run(p, &pos, 40); T(!mp_playing(p, NULL), "played once, then over");
    from = pos; run(p, &pos, 2 * D); T(ons(from + D, pos, at, 64) == 0, "silent after the end");
    /* stop on the bar */
    pos = 0; mp_play(p, a, &t, 999, 0, MP_NOW); run(p, &pos, 44100); mp_stop(p, MP_BAR); T(!mp_playing(p, a), "stopping"); run(p, &pos, 44100 * 3); k = ons(0, pos, at, 64); T(k == 4, "4 beats, then silence: %d", k);
    /* taken up again in the middle: beat 5.5 on, next beep half a beat later */
    pos = 0; mp_play(p, a, &t, 999, 5 * MTICKS + MTICKS / 2, MP_NOW); run(p, &pos, 44100); T(abs(mp_position(p) - (7 * MTICKS + MTICKS / 2 - 154)) <= 1, "position %d", mp_position(p)); k = ons(0, pos, at, 64); T(k == 2 && abs(at[0] - D - 11025) <= 1, "first beep at %d", at[0]);
    /* volume: -6 dB halves, -96 and below is silence */
    mp_volume(p, -602); run(p, &pos, 44100); int m = 0; for (int i = pos - 22050; i < pos; i++) if (out[2 * i] > m) m = out[2 * i]; T(abs(m - 3536) < 20, "half as loud: %d", m); mp_volume(p, -9600); run(p, &pos, 44100); T(!ons(pos - 20000, pos, at, 64), "silent");
    mp_free(p); T(a->refs == 1 && b->refs == 1 && c->refs == 1, "references %ld %ld %ld", a->refs, b->refs, c->refs); mstyle_free(a); mstyle_free(b); mstyle_free(c);
    /* a note from before the bar line comes early, in the first bar, where a pattern follows another, and where a piece takes over; a long note is cut at the change */
    MStyle *e = beeps(120, 10000, 8); e->part->n[0].t = -MTICKS / 16; e->part->n[7].dur = 40 * MTICKS; e->ch[0].bank->i->r->loop = 1; e->ch[0].bank->i->r->ll = 1900; e->ch[0].bank->i->r->overlap = 1; for (int i = 0; i < 7; i++) e->part->n[i].dur = 20; a = beeps(120, 20000, 8); a->part->n[0].t = -MTICKS / 16;
    p = mp_new(44100, 5); mp_dry(p); pos = 0; mp_play(p, e, &t, 999, 0, MP_NOW); run(p, &pos, 22050 * 7); mp_play(p, a, &t, 999, 0, MP_BAR); run(p, &pos, 22050 * 4); int early = 22050 / 16; k = ons(0, pos, at, 64);
    T(abs(at[0] - D + early) <= 1 && abs(at[1] - D - 22050) <= 1, "early at the start: %d", at[0]); int c8 = 8 * 22050 + D, j = 0; for (int i = c8 - early - 60; i < c8; i++) if (!j && out[2 * i] > out[2 * (c8 - early - 60)] * 2) j = i; T(abs(j - (c8 - early)) <= 2, "early into the next piece: %d", j - c8 + early);
    T(out[2 * (c8 + 3000)] == 0, "the old piece is cut: %d", out[2 * (c8 + 3000)]); mp_free(p); T(e->refs == 1 && a->refs == 1, "references"); mstyle_free(e); mstyle_free(a);
    /* note names: C major 7 */
    T(mnote_key(60, 0) == 60 && mnote_key(0x5000, 14) == 60 && mnote_key(0x5100, 14) == 64 && mnote_key(0x5210, 14) == 69 && mnote_key(0x5300, 14) == 71 && mnote_key(0x5310, 14) == 72 && mnote_key(0x500F, 14) == 59 && mnote_key(0x5001, 14) == 61, "keys");
    /* files that aren't, or stop short */
    static const uint8_t junk[] = "RIFF\xff\xff\xff\xff" "DMSTLIST\xf0\xff\xff\x7fpttnptnh\x0a\0\0\0"; T(!mstyle_parse(junk, sizeof junk), "junk style"); uint8_t *q = malloc(16); memcpy(q, "RIFF\x08\0\0\0DLS lins", 16); T(!mbank_parse(q, 16), "junk bank"); MTemplate z; T(!mtemplate_parse(junk, 10, &z), "junk template");
    printf("music player: %d checks, %d failed\n", n, bad); return bad != 0;
}
