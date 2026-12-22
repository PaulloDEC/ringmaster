/* Can the game's music be played without DirectMusic? A small experiment, not the real thing: reads a style (.sty) and its sample
 * bank (.dls), picks patterns and variations at random as DirectMusic does, and writes a WAV.
 *   probe <music folder> <style file> <seconds> <out.wav> [seed]
 * Left out: vibrato and pitch envelopes, gradual curves (they jump to the end value), channels without a bank (General MIDI), ADPCM samples. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#include <strings.h>
#include <time.h>
typedef uint8_t u8; typedef uint32_t u32; typedef uint16_t u16;
#define RATE 44100
#define PPQ 768
static u32 r4(const u8 *p) { u32 v; memcpy(&v, p, 4); return v; }
static u16 r2(const u8 *p) { u16 v; memcpy(&v, p, 2); return v; }
static u8 *slurp(const char *f, long *n) { FILE *h = fopen(f, "rb"); if (!h) return NULL; fseek(h, 0, SEEK_END); *n = ftell(h); rewind(h); u8 *b = malloc(*n); if (fread(b, 1, *n, h) != (size_t)*n) exit(1); fclose(h); return b; }
/* next chunk in [*p, e): 1 = found; a LIST or RIFF gives its form type and inner data */
typedef struct { char id[5]; const u8 *d, *e, *at, *end; } Ck;
static int next(Ck *c)
{
    const u8 **p = &c->at, *e = c->end;
    if (*p + 8 > e) return 0;
    u32 n = r4(*p + 4); const u8 *d = *p + 8; if (n > (u32)(e - d)) n = e - d;
    memcpy(c->id, *p, 4); c->id[4] = 0; c->d = d; c->e = d + n;
    if (!strcmp(c->id, "LIST") || !strcmp(c->id, "RIFF")) { memcpy(c->id, d, 4); c->d = d + 4; }
    *p = d + n + (n & 1); return 1;
}
#define EACH(c, a, b) for (Ck c = { .at = (a), .end = (b) }; next(&c); )

/* ---- sample bank */
typedef struct { const int16_t *s; int n, rate, unity, fine, atten, loop, ls, ll; } Wave;
typedef struct { double attack, decay, sustain, release, pan; } Art;
typedef struct { int k0, k1, group, wave, ws, unity, fine, atten, loop, ls, ll; Art a; } Region;
typedef struct { u32 patch; Art a; Region *r; int nr; } Inst;
static Wave wv[256]; static int nw; static Inst in[64]; static int ni; static u32 wofs[256];
static double tc(int32_t s) { return s == (int32_t)0x80000000 ? 0 : pow(2, s / (1200.0 * 65536)); }
static void articul(const u8 *d, Art *a)
{
    for (u32 i = 0, n = r4(d + 4); i < n; i++) {
        const u8 *q = d + 8 + 12 * i; int dst = r2(q + 4); int32_t v = (int32_t)r4(q + 8); if (r2(q) || r2(q + 2)) continue;
        if (dst == 0x206) a->attack = tc(v); if (dst == 0x207) a->decay = tc(v); if (dst == 0x209) a->release = tc(v); if (dst == 0x20A) a->sustain = v / 65536.0 / 1000; if (dst == 4) a->pan = v / 65536.0 / 500;
    }
}
static void wsmp(const u8 *d, int *u, int *f, int *at, int *lo, int *ls, int *ll) { *u = r2(d + 4); *f = (int16_t)r2(d + 6); *at = (int32_t)r4(d + 8); *lo = r4(d + 16) != 0; if (*lo) { const u8 *q = d + r4(d); *ls = r4(q + 8); *ll = r4(q + 12); } }
static void bank(const u8 *b, long n)
{
    const u8 *wbase = NULL; int nof = 0;
    EACH(R, b, b + n) EACH(c, R.d, R.e) {
        if (!strcmp(c.id, "ptbl")) { nof = r4(c.d + 4); for (int i = 0; i < nof && i < 256; i++) wofs[i] = r4(c.d + r4(c.d) + 4 * i); }
        if (!strcmp(c.id, "wvpl")) { wbase = c.d; EACH(w, c.d, c.e) if (!strcmp(w.id, "wave")) {
            Wave *v = &wv[nw]; int ok = 0, tag = 0; u32 at = (u32)(w.d - 12 - wbase);
            EACH(x, w.d, w.e) { if (!strcmp(x.id, "fmt ")) { tag = r2(x.d); v->rate = r4(x.d + 4); ok = tag == 1 && r2(x.d + 14) == 16 && r2(x.d + 2) == 1; }
                if (!strcmp(x.id, "data")) { v->s = (const int16_t *)x.d; v->n = (x.e - x.d) / 2; }
                if (!strcmp(x.id, "wsmp")) wsmp(x.d, &v->unity, &v->fine, &v->atten, &v->loop, &v->ls, &v->ll); }
            if (!ok) { v->n = 0; fprintf(stderr, "sample %d: format %d not played\n", nw, tag); }
            for (int i = 0; i < nof; i++) if (wofs[i] == at) wofs[i] = 0x80000000u | nw;
            nw++; } }
        if (!strcmp(c.id, "lins")) { EACH(i, c.d, c.e) if (!strcmp(i.id, "ins ")) {
            Inst *q = &in[ni++]; Art d0 = { 0, 0, 1, 0.01, 0 }; q->a = d0; q->r = calloc(256, sizeof(Region));
            { EACH(x, i.d, i.e) { if (!strcmp(x.id, "insh")) { u32 bk = r4(x.d + 4); q->patch = (bk & 0x80000000u) | (bk & 0x7F00) << 8 | (bk & 0x7F) << 8 | r4(x.d + 8); }
                if (!strcmp(x.id, "lart")) { EACH(y, x.d, x.e) if (!strcmp(y.id, "art1")) articul(y.d, &q->a); } } }
            EACH(x, i.d, i.e) if (!strcmp(x.id, "lrgn")) { EACH(g, x.d, x.e) if (!strcmp(g.id, "rgn ")) {
                Region *r = &q->r[q->nr++]; r->a = q->a;
                EACH(y, g.d, g.e) { if (!strcmp(y.id, "rgnh")) { r->k0 = r2(y.d); r->k1 = r2(y.d + 2); r->group = r2(y.d + 10); }
                    if (!strcmp(y.id, "wlnk")) r->wave = r4(y.d + 8); if (!strcmp(y.id, "wsmp")) { r->ws = 1; wsmp(y.d, &r->unity, &r->fine, &r->atten, &r->loop, &r->ls, &r->ll); }
                    if (!strcmp(y.id, "lart")) { EACH(z, y.d, y.e) if (!strcmp(z.id, "art1")) articul(z.d, &r->a); } } } } } }
    }
}

/* ---- style */
typedef struct { u8 ts[4], id[16]; int meas, mode; const u8 *note, *notee, *crv, *crve; u32 var[32]; } Part;
typedef struct { u8 ts[4]; int meas, nref; struct { int part, ch; } ref[64]; } Pattern;
static Part part[512]; static int np; static Pattern pat[64]; static int npat; static double tempo = 120;
static struct { u32 patch, flags; int vol, pan, tr, has; Inst *i; char file[64]; } chan[16];
static void style(const u8 *b, long n, const char *dir)
{
    char bankf[64] = "";
    { EACH(R, b, b + n) EACH(c, R.d, R.e) {
        if (!strcmp(c.id, "styh")) { double t; memcpy(&t, c.d + 4, 8); tempo = t; }
        if (!strcmp(c.id, "part")) { Part *q = &part[np++]; EACH(x, c.d, c.e) {
            if (!strcmp(x.id, "prth")) { memcpy(q->ts, x.d, 4); memcpy(q->var, x.d + 4, 128); memcpy(q->id, x.d + 132, 16); q->meas = r2(x.d + 148); q->mode = x.d[150]; }
            if (!strcmp(x.id, "note")) { q->note = x.d; q->notee = x.e; } if (!strcmp(x.id, "crve")) { q->crv = x.d; q->crve = x.e; } } }
        if (!strcmp(c.id, "DMBD")) { EACH(l, c.d, c.e) if (!strcmp(l.id, "lbil")) { EACH(k, l.d, l.e) if (!strcmp(k.id, "lbin")) { int ch = -1; EACH(x, k.d, k.e) {
            if (!strcmp(x.id, "bins")) { ch = r4(x.d + 24) & 15; chan[ch].patch = r4(x.d); chan[ch].flags = r4(x.d + 28); chan[ch].pan = x.d[32]; chan[ch].vol = x.d[33]; chan[ch].tr = (int16_t)r2(x.d + 34); chan[ch].has = 0; }
            if (!strcmp(x.id, "DMRF")) { EACH(y, x.d, x.e) if (!strcmp(y.id, "file") && ch >= 0) { int i = 0; for (; i < 63 && y.d + 2 * i < y.e && y.d[2 * i]; i++) bankf[i] = y.d[2 * i]; bankf[i] = 0; chan[ch].has = 1; } } } } } }
    } }
    { EACH(R, b, b + n) EACH(c, R.d, R.e) if (!strcmp(c.id, "pttn")) { Pattern *q = &pat[npat++]; EACH(x, c.d, c.e) {
        if (!strcmp(x.id, "ptnh")) { memcpy(q->ts, x.d, 4); q->meas = r2(x.d + 8); }
        if (!strcmp(x.id, "pref")) { EACH(y, x.d, x.e) if (!strcmp(y.id, "prfc")) for (int i = 0; i < np; i++) if (!memcmp(part[i].id, y.d, 16)) { q->ref[q->nref].part = i; q->ref[q->nref++].ch = r2(y.d + 16); break; } } } } }
    char f[600]; long m; snprintf(f, sizeof f, "%s/%s", dir, bankf); u8 *d = slurp(f, &m); if (!d) { fprintf(stderr, "no bank %s\n", f); exit(1); } bank(d, m);
    for (int c = 0; c < 16; c++) if (chan[c].has) for (int i = 0; i < ni; i++) if (in[i].patch == chan[c].patch) chan[c].i = &in[i];
}

/* ---- events and synthesiser */
typedef struct { double t; int type, ch, a, b; double dur; } Ev;     /* 0 note, 1 controller, 2 pitch bend */
static Ev *ev; static int ne, ce;
static void add(Ev e) { if (ne == ce) ev = realloc(ev, (ce = ce * 2 + 4096) * sizeof *ev); ev[ne++] = e; }
static int cmp(const void *a, const void *b) { const Ev *x = a, *y = b; return x->t < y->t ? -1 : x->t > y->t ? 1 : y->type - x->type; }
/* a note written as octave, step in the chord, step in the scale, accidental; the only chord in the game's files is C major 7 */
static int pitch(int v, int mode)
{
    static const int chord[4] = { 0, 4, 7, 11 }, scale[7] = { 0, 2, 4, 5, 7, 9, 11 };
    if (!mode) return v;
    int oct = v >> 12, cp = v >> 8 & 15, sp = v >> 4 & 15, ac = v & 15; if (ac > 7) ac -= 16;
    int k = chord[cp & 3] + 12 * (cp >> 2), i = 0; while (scale[i] != k % 12) i++;
    i += sp; return oct * 12 + k / 12 * 12 + scale[i % 7] + 12 * (i / 7) + ac;
}
typedef struct { int on, ch, key, group, rel; Region *r; const Wave *w; double pos, step, amp, env, t, end, l, rr; int stage; } Voice;
static Voice vo[256]; static double cc7[16], bend[16];
int main(int argc, char **argv)
{
    if (argc < 5) return 1;
    long n; char f[600]; snprintf(f, sizeof f, "%s/%s", argv[1], argv[2]); u8 *b = slurp(f, &n); if (!b) return 1;
    srand(argc > 5 ? atoi(argv[5]) : 1); style(b, n, argv[1]);
    double secs = atof(argv[3]), tick = 60.0 / tempo / PPQ, at = 0; int left = 0, outside = 0, nobank = 0, notes = 0;
    while (at < secs) {
        Pattern *p = &pat[rand() % npat]; double mlen = PPQ * 4.0 * p->ts[0] / p->ts[1], plen = p->meas * mlen;
        for (int i = 0; i < p->nref; i++) {
            Part *q = &part[p->ref[i].part]; int ch = p->ref[i].ch & 15; u32 bit = 1u << (rand() & 31); double grid = PPQ * 4.0 / q->ts[1] / r2(q->ts + 2), len = q->meas * mlen;
            for (double o = 0; o < plen && len > 0; o += len) {
                if (q->note) for (const u8 *x = q->note + 4; x + r4(q->note) <= q->notee; x += r4(q->note)) if (r4(x + 4) & bit) {
                    double t = o + (int32_t)r4(x) * grid + (int16_t)r2(x + 12); if (t >= plen) continue; notes++;
                    int m = x[21] == 16 ? q->mode : x[21], k = pitch(r2(x + 14), m) + (chan[ch].flags & 0x80 ? chan[ch].tr : 0), v = x[16] - x[19] / 2 + (x[19] ? rand() % (x[19] + 1) : 0);
                    if (!chan[ch].i) { nobank++; continue; }
                    add((Ev){ at + t * tick, 0, ch, k, v < 1 ? 1 : v > 127 ? 127 : v, (int32_t)r4(x + 8) * tick }); }
                if (q->crv) for (const u8 *x = q->crv + 4; x + r4(q->crv) <= q->crve; x += r4(q->crv)) if (r4(x + 4) & bit) {
                    double t = o + (int32_t)r4(x) * grid + (int16_t)r2(x + 16); if (t >= plen) continue; int et = x[24], val = (int16_t)r2(x + 20);
                    if (et == 3) add((Ev){ at + t * tick, 2, ch, val, 0, 0 }); if (et == 4 && x[26] == 7) add((Ev){ at + t * tick, 1, ch, val, 0, 0 }); }
            }
        }
        at += plen * tick;
    }
    qsort(ev, ne, sizeof *ev, cmp);
    int total = secs * RATE, e = 0, peakv = 0; float *mix = calloc(total, 8); double peak = 0;
    for (int c = 0; c < 16; c++) cc7[c] = chan[c].vol / 127.0;
    clock_t t0 = clock();
    for (int s = 0; s < total; s++) {
        double now = (double)s / RATE;
        for (; e < ne && ev[e].t <= now; e++) { Ev *x = &ev[e];
            if (x->type == 1) cc7[x->ch] = x->a / 127.0; else if (x->type == 2) bend[x->ch] = (x->a - 8192) / 8192.0 * 2;
            else { Inst *i = chan[x->ch].i; Region *r = NULL; for (int k = 0; k < i->nr; k++) if (x->a >= i->r[k].k0 && x->a <= i->r[k].k1) { r = &i->r[k]; break; }
                if (!r) { outside++; continue; } u32 wi = r->wave < 256 ? wofs[r->wave] : 0; if (!(wi & 0x80000000u)) continue; const Wave *w = &wv[wi & 0xFFFF]; if (!w->n) continue;
                if (r->group) for (int k = 0; k < 256; k++) if (vo[k].on && vo[k].ch == x->ch && vo[k].group == r->group) vo[k].on = 0;
                int k = 0; while (k < 255 && vo[k].on) k++; Voice *q = &vo[k]; int un = r->ws ? r->unity : w->unity, fi = r->ws ? r->fine : w->fine, at2 = r->ws ? r->atten : w->atten;
                *q = (Voice){ .on = 1, .ch = x->ch, .key = x->a, .group = r->group, .r = r, .w = w, .end = x->t + x->dur, .env = r->a.attack > 0.001 ? 0 : 1, .stage = r->a.attack > 0.001 ? 0 : 1 };
                q->step = pow(2, (x->a - un + fi / 100.0) / 12) * w->rate / RATE; q->amp = pow(x->b / 127.0, 2) * pow(10, at2 / 65536.0 / 200);
                double pn = (chan[x->ch].flags & 0x20 ? (chan[x->ch].pan - 64) / 64.0 : 0) + r->a.pan; if (pn < -1) pn = -1; if (pn > 1) pn = 1; q->l = cos((pn + 1) * M_PI / 4); q->rr = sin((pn + 1) * M_PI / 4); } }
        double L = 0, R = 0; int act = 0;
        for (int k = 0; k < 256; k++) if (vo[k].on) { Voice *q = &vo[k]; Art *a = &q->r->a; act++;
            if (now >= q->end) q->stage = 3;
            if (q->stage == 0) { q->env += 1 / (a->attack * RATE); if (q->env >= 1) q->env = 1, q->stage = 1; }
            else if (q->stage == 1) { double sl = pow(10, -96 * (1 - a->sustain) / 20); if (a->decay > 0.001 && q->env > sl) q->env *= pow(10, -96 / 20.0 / (a->decay * RATE)); else q->env = a->sustain >= 1 ? 1 : sl, q->stage = 2; }
            else if (q->stage == 3) { q->env *= pow(10, -96 / 20.0 / ((a->release > 0.005 ? a->release : 0.005) * RATE)); if (q->env < 2e-5) { q->on = 0; continue; } }
            int i = q->pos; const Wave *w = q->w; int lo = q->r->ws ? q->r->loop : w->loop, ls = q->r->ws ? q->r->ls : w->ls, ll = q->r->ws ? q->r->ll : w->ll;
            if (i >= w->n - 1) { q->on = 0; continue; } double fr = q->pos - i, v = (w->s[i] * (1 - fr) + w->s[i + 1] * fr) / 32768 * q->amp * q->env * cc7[q->ch] * cc7[q->ch];
            L += v * q->l; R += v * q->rr; q->pos += q->step * (bend[q->ch] ? pow(2, bend[q->ch] / 12) : 1); if (lo && ll > 0) while (q->pos >= ls + ll) q->pos -= ll; }
        if (act > peakv) peakv = act; mix[2 * s] = L; mix[2 * s + 1] = R; if (fabs(L) > peak) peak = fabs(L); if (fabs(R) > peak) peak = fabs(R);
    }
    fprintf(stderr, "%s: %.1f bpm, %d patterns, %d notes (%d on channels without a bank, %d outside every key range), %d voices at most, peak %.2f, %.0f times faster than real time\n",
        argv[2], tempo, npat, notes, nobank, outside, peakv, peak, secs / ((double)(clock() - t0) / CLOCKS_PER_SEC));
    FILE *o = fopen(argv[4], "wb"); u32 h[11] = { 0x46464952, 36 + total * 4, 0x45564157, 0x20746d66, 16, 0x00020001, RATE, RATE * 4, 0x00100004, 0x61746164, total * 4 }; fwrite(h, 4, 11, o);
    for (int i = 0; i < 2 * total; i++) { int16_t v = (int16_t)(mix[i] / (peak > 0 ? peak : 1) * 29000); fwrite(&v, 2, 1, o); } fclose(o); (void)left; return 0;
}
