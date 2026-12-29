#include "player.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define VOICES 96
#define BLOCK 64
#define HEADROOM 1.0                                     /* a full-scale sample at full volume, before pan: as measured against DirectMusic */
#define LEAD 0.1                                         /* seconds: everything sounds this much after its place in the bar, so notes written before the bar line can come early */
/* one timeline for all of it, in frames. m: the event's place in the music; t: when it sounds */
typedef struct { double t, m; int order, gen; uint8_t kind, ch, key, vel; double v, dur; MStyle *s; } Ev;
enum { E_CUT, E_FREE, E_BAND, E_VOL, E_PAN, E_EXPR, E_BEND, E_NOTE };
typedef struct { const MEnv *e; double v; int stage; } Env;                                /* v: 0..1, 1 = loud; decay and release run on a dB scale */
typedef struct {
    int on, kill, ch, key, gen; const MRegion *r; const MWave *w; MStyle *hold; double pos, cents, amp; Env a, p; double left; float l, rr; int fresh;
} Voice;
typedef struct { MStyle *s; MTemplate t; int repeats; int32_t start; int when; } Piece;
struct MPlayer {
    int rate, groove; uint32_t rnd;
    Piece now, next; int stopping;                       /* next.s: waiting for `at`; stopping: silence at `at` */
    double pos, at, pat0, pat1;                          /* ticks into the piece; the pattern on now runs from pat0 to pat1 */
    int grv; Ev *ev; int nev, cev, iev;
    double clock; int gen;                               /* frames so far; counts the pieces, so that a cut spares what the next one began */
    int dry; float lim[2 * 64], need[64]; int lpos; float lg; float *rv; int rlen[8], rpos[8]; float rfb[8]; double rdc[2];
    double vol[MCHANS], expr[MCHANS], pan[MCHANS], bend[MCHANS]; uint8_t bendback[MCHANS];
    double master, gain; Voice v[VOICES]; MStats st;
};

static uint32_t rnd(MPlayer *p) { p->rnd ^= p->rnd << 13; p->rnd ^= p->rnd >> 17; p->rnd ^= p->rnd << 5; return p->rnd; }
static int pick(MPlayer *p, int n) { return n > 1 ? (int)((rnd(p) >> 4) % (uint32_t)n) : 0; }

/* ---- reverb. DirectMusic's synthesizer adds one unless told otherwise, and the game doesn't tell it. Measured on its output: the tail falls 60 dB in
 * 1.0 second, at all pitches alike. Ours: 8 delay lines feeding each other. */
#define WET 0.305
#define DRY 0.95
static int reverb_new(MPlayer *p)
{
    static const double ms[8] = { 22.7, 26.1, 29.9, 33.7, 38.3, 43.9, 49.1, 55.7 }; int all = 0;
    for (int i = 0; i < 8; i++) { p->rlen[i] = (int)(ms[i] * p->rate / 1000) | 1; p->rfb[i] = (float)pow(10, -3.0 * p->rlen[i] / p->rate); all += p->rlen[i]; }
    p->rv = calloc(all, sizeof *p->rv); return p->rv != NULL;
}
static void reverb(MPlayer *p, float *x, int n)
{
    for (int i = 0; i < n; i++) {
        float *b = p->rv, y[8], sum = 0, *at[8], l = x[2 * i], r = x[2 * i + 1];
        for (int k = 0; k < 8; k++) { at[k] = b + p->rpos[k]; y[k] = *at[k] * p->rfb[k]; sum += y[k]; if (++p->rpos[k] >= p->rlen[k]) p->rpos[k] = 0; b += p->rlen[k]; }
        sum *= 0.25f;                                    /* each line gets all the others, turned so that nothing is gained or lost */
        for (int k = 0; k < 8; k++) *at[k] = y[k] - sum + (k & 1 ? r : l) * (k & 2 ? -0.5f : 0.5f) + 1e-9f;
        x[2 * i] = l * (float)DRY + (float)WET * (y[0] - y[2] + y[4] + y[6] + y[1] - y[7]); x[2 * i + 1] = r * (float)DRY + (float)WET * (y[1] - y[3] + y[5] + y[7] + y[2] - y[4]);
    }
}

/* the loudest pieces go over the top at full volume, where DirectMusic just cuts the tops off. This turns the sound down for as long as it takes: it sees
 * 64 samples ahead, and does nothing at all below its limit */
static void limiter(MPlayer *p, float *x, int n)
{
    const float up = 1 - expf(-1.0f / (0.12f * p->rate)), top = 31800;
    for (int i = 0; i < n; i++) {
        float a = fmaxf(fabsf(x[2 * i]), fabsf(x[2 * i + 1])), low = 1, l = p->lim[2 * p->lpos], r = p->lim[2 * p->lpos + 1];
        p->need[p->lpos] = a > top ? top / a : 1; p->lim[2 * p->lpos] = x[2 * i]; p->lim[2 * p->lpos + 1] = x[2 * i + 1]; p->lpos = (p->lpos + 1) & 63;
        if (p->lg < 1 || a > top) for (int k = 0; k < 64; k++) if (p->need[k] < low) low = p->need[k];
        p->lg += (low - p->lg) * (low < p->lg ? 0.08f : up); if (p->lg > 0.9999f && low >= 1) p->lg = 1;
        x[2 * i] = l * p->lg; x[2 * i + 1] = r * p->lg;
    }
}

MPlayer *mp_new(int rate, uint32_t seed)
{
    MPlayer *p = calloc(1, sizeof *p); if (!p) return NULL;
    p->rate = rate; p->rnd = seed ? seed : 1; p->master = p->gain = 1; p->lg = 1; for (int i = 0; i < 64; i++) p->need[i] = 1; p->grv = 1;
    for (int c = 0; c < MCHANS; c++) p->vol[c] = p->expr[c] = 1, p->pan[c] = 64;
    if (!reverb_new(p)) { free(p); return NULL; }
    return p;
}
static void drop(Voice *v) { v->on = 0; mstyle_free(v->hold); v->hold = NULL; }
void mp_free(MPlayer *p)
{
    if (!p) return;
    for (int i = 0; i < VOICES; i++) if (p->v[i].on) drop(&p->v[i]);
    for (int i = p->iev; i < p->nev; i++) if (p->ev[i].kind <= E_FREE) mstyle_free(p->ev[i].s);
    mstyle_free(p->now.s); mstyle_free(p->next.s); free(p->ev); free(p->rv); free(p);
}
const MStats *mp_stats(const MPlayer *p) { return &p->st; }
int mp_playing(const MPlayer *p, const MStyle *s) { return s ? (p->now.s == s && !(p->stopping && !p->next.s)) || p->next.s == s : p->now.s || p->next.s; }
int32_t mp_position(const MPlayer *p) { if (!p->now.s) return -1; double t = p->pos - LEAD * p->now.s->tempo / 60 * MTICKS; return t > 0 ? (int32_t)t : 0; }
void mp_volume(MPlayer *p, int hdb) { p->master = hdb <= -9600 ? 0 : pow(10, hdb / 2000.0); }
void mp_dry(MPlayer *p) { p->dry = 1; }
void mp_groove(MPlayer *p, int offset) { p->groove = offset; }

static double border(const MPlayer *p, int when)
{
    double u = when == MP_BAR ? p->now.s->bar : when == MP_BEAT ? MTICKS : 0;
    return u > 0 ? ceil((p->pos - 1e-6) / u) * u : p->pos;
}
void mp_play(MPlayer *p, MStyle *s, const MTemplate *t, int repeats, int32_t start, int when)
{
    mstyle_free(p->next.s);
    __sync_add_and_fetch(&s->refs, 1); p->next = (Piece){ s, *t, repeats, start > 0 && start < t->len ? start : 0, when };
    p->at = p->now.s ? border(p, when) : 0;
}
void mp_stop(MPlayer *p, int when)
{
    mstyle_free(p->next.s); p->next.s = NULL;
    if (p->now.s) { p->stopping = 1; p->at = border(p, when); }
}

/* ---- sequencer */
/* e.t in ticks from `base`, which is a frame */
static void add(MPlayer *p, Ev e, double base, double tick)
{
    if (p->nev == p->cev) { int c = p->cev * 2 + 1024; Ev *q = realloc(p->ev, c * sizeof *q); if (!q) return; p->ev = q; p->cev = c; }
    e.order = p->nev; e.m = base + e.t * tick; e.t = e.m + LEAD * p->rate; e.dur *= tick; e.gen = p->gen; p->ev[p->nev++] = e;
}
static int before(const void *a, const void *b)
{
    const Ev *x = a, *y = b;
    if (x->t != y->t) return x->t < y->t ? -1 : 1;
    int a1 = x->kind == E_NOTE ? 2 : x->kind > E_BAND, b1 = y->kind == E_NOTE ? 2 : y->kind > E_BAND;      /* cuts first, then controllers, then the notes that need them */
    if (a1 != b1) return a1 - b1;
    return x->order - y->order;
}
static void sorted(MPlayer *p)
{
    if (p->iev) { memmove(p->ev, p->ev + p->iev, (p->nev - p->iev) * sizeof *p->ev); p->nev -= p->iev; p->iev = 0; }
    for (int i = 0; i < p->nev; i++) p->ev[i].order = i;
    qsort(p->ev, p->nev, sizeof *p->ev, before);
}
/* what was planned from here on won't happen */
static void trim(MPlayer *p) { int k = p->iev; for (int i = p->iev; i < p->nev; i++) if (p->ev[i].kind <= E_BAND || p->ev[i].m < p->clock - 0.6) p->ev[k++] = p->ev[i]; p->nev = k; }
static int spread(int r) { return r <= 190 ? r : r <= 212 ? (r - 190) * 5 + 190 : r <= 232 ? (r - 212) * 10 + 300 : (r - 232) * 50 + 500; }    /* DirectMusic's packed ranges, in ticks */
static int vary(MPlayer *p, int range) { return range > 0 ? pick(p, range + 1) - range / 2 : 0; }
static void curve(MPlayer *p, const MCurve *c, int ch, double t, double base, double tick)
{
    static const uint8_t kinds[12] = { [7] = E_VOL, [10] = E_PAN, [11] = E_EXPR };
    int kind = c->type == 3 ? E_BEND : kinds[c->cc]; Ev e = { .t = t, .kind = (uint8_t)kind, .ch = (uint8_t)ch, .v = c->to, .vel = c->flags & 1 };
    if (c->shape != 1 && c->dur > 0) for (int i = 0, n = c->dur / 12 + 1; i < n; i++) {
        double x = (double)i / n, y = c->shape == 0 ? x : c->shape == 2 ? x * x : c->shape == 3 ? sqrt(x) : (1 - cos(x * M_PI)) / 2;
        Ev q = e; q.t = t + x * c->dur; q.v = c->from + y * (c->to - c->from); add(p, q, base, tick);
    }
    if (c->shape != 1 && c->dur > 0) e.t = t + c->dur;
    add(p, e, base, tick);
}
static double tick(const MPlayer *p) { return p->rate * 60.0 / p->now.s->tempo / MTICKS; }         /* frames to a tick */
/* picks the pattern that begins at pat0, and plans all of it */
static void pattern(MPlayer *p)
{
    MStyle *s = p->now.s; int g = p->grv + p->groove, fit[256], n = 0;
    if (g < 1) g = 1;
    if (g > 100) g = 100;
    for (int i = 0; i < s->npat && n < 256; i++) if (g >= s->pat[i].g0 && g <= s->pat[i].g1) fit[n++] = i;
    if (!n) for (int i = 0; i < s->npat && n < 256; i++) if (s->pat[i].g0 != 255) fit[n++] = i;
    trim(p); p->pat0 = p->pos; p->pat1 = p->pos + p->now.t.len; if (!n) return;
    double tk = tick(p), base = p->clock;
    const MPattern *q = &s->pat[fit[pick(p, n)]]; p->pat1 = p->pos + q->len; p->st.patterns++;
    for (int i = 0; i < q->np; i++) {
        const MPart *a = &s->part[q->p[i].part]; int ch = q->p[i].ch, k = 0, var = 0; if (a->len <= 0) continue;
        for (int b = 0; b < 32; b++) k += a->valid >> b & 1;
        if (!k) continue;
        for (int w = pick(p, k), b = 0; b < 32; b++) if ((a->valid >> b & 1) && !w--) { var = b; break; }
        for (int32_t o = 0; o < q->len; o += a->len) {
            for (int j = 0; j < a->nc; j++) if ((a->c[j].vars >> var & 1) && o + a->c[j].t < q->len) curve(p, &a->c[j], ch, o + a->c[j].t, base, tk);
            for (int j = 0; j < a->nn; j++) if ((a->n[j].vars >> var & 1) && o + a->n[j].t < q->len) {
                const MNote *m = &a->n[j]; int vel = m->vel + vary(p, m->velrange), key = mnote_key(m->value, m->mode);
                Ev e = { .t = o + m->t + vary(p, spread(m->timerange)), .kind = E_NOTE, .ch = (uint8_t)ch, .dur = m->dur + vary(p, spread(m->durrange)) };
                key += s->ch[ch].tr; if (key < 0 || key > 127) continue;
                e.key = (uint8_t)key; e.vel = (uint8_t)(vel < 1 ? 1 : vel > 127 ? 127 : vel); if (e.dur < 1) e.dur = 1;
                e.s = s; add(p, e, base, tk);
            }
        }
    }
    sorted(p);
}
/* the piece's next command: the first after `pos`, or its end */
static double nextcmd(const MPlayer *p) { for (int i = 0; i < p->now.t.ncmd; i++) if (p->now.t.cmd[i].t > p->pos + 0.5) return p->now.t.cmd[i].t; return p->now.t.len; }
static void groove_at(MPlayer *p) { for (int i = 0; i < p->now.t.ncmd; i++) if (p->now.t.cmd[i].t <= p->pos + 0.5) p->grv = p->now.t.cmd[i].groove; }
/* the piece on now is over: at once and with everything it had sounding (cut), as DirectMusic stops, or once its last notes are done */
static void end(MPlayer *p, int cut) { trim(p); p->gen++; add(p, (Ev){ .kind = cut ? E_CUT : E_FREE, .s = p->now.s }, p->clock, 1); p->now.s = NULL; p->stopping = 0; sorted(p); }
static void begin(MPlayer *p)
{
    if (p->now.s) end(p, 1);
    p->now = p->next; p->next.s = NULL; p->stopping = 0; p->grv = 1; p->pos = 0; double skip = p->now.start, at = p->clock, tk = tick(p);
    add(p, (Ev){ .kind = E_BAND, .s = p->now.s }, p->clock, 1);
    groove_at(p); if (skip <= 0) { pattern(p); return; }
    /* taken up again after a pause: the pattern that would be on; its controllers up to here count, its notes don't */
    for (;;) { double e = nextcmd(p); if (e > skip) break; p->pos = e; groove_at(p); }
    p->clock = at - (skip - p->pos) * tk; pattern(p); p->clock = at; p->pos = skip; int k = p->iev;
    for (int i = p->iev; i < p->nev; i++) { Ev e = p->ev[i]; if (e.gen == p->gen && e.kind > E_BAND && e.m < at - 0.6) { if (e.kind == E_NOTE) continue; e.t = at + LEAD * p->rate; } p->ev[k++] = e; }
    p->nev = k; sorted(p);
}

/* ---- synthesiser */
static void env_step(Env *q, double frames, double rate)
{
    const MEnv *e = q->e; double k = frames / rate, floor_ = e->sustain >= 1 ? 1 : e->sustain <= 0 ? 0 : e->sustain;
    if (q->stage == 0) { if (e->attack > 0.001) q->v += k / e->attack; else q->v = 1; if (q->v >= 1) q->v = 1, q->stage = 1; return; }
    if (q->stage == 1) { if (e->decay > 0.001) q->v -= k / e->decay; else q->v = floor_; if (q->v <= floor_) q->v = floor_, q->stage = 2; return; }
    if (q->stage == 3) { double r = e->release > 0.003 ? e->release : 0.003; q->v -= k / r; if (q->v < 0) q->v = 0; }
}
/* the attack rises evenly in loudness; from then on the envelope is a straight line in dB, 96 from top to bottom */
static double env_gain(const Env *q) { return q->stage == 0 ? q->v : q->v <= 0 ? 0 : pow(10, (q->v - 1) * 96 / 20); }
static void env_off(Env *q) { if (q->stage == 0) q->v = q->v > 1.6e-5 ? 1 + 20 * log10(q->v) / 96 : 0; q->stage = 3; }

static void note(MPlayer *p, const Ev *e)
{
    MStyle *s = e->s; MInst *in = s->ch[e->ch].inst; MBank *b = s->ch[e->ch].bank;
    p->st.notes++;
    if (!in || !b) { p->st.noinst++; return; }
    const MRegion *r = NULL; for (int i = 0; i < in->nr; i++) if (e->key >= in->r[i].k0 && e->key <= in->r[i].k1) { r = &in->r[i]; break; }
    if (!r) { p->st.nokey++; return; }
    const MWave *w = &b->w[r->wave]; if (w->n < 4) { p->st.nosample++; return; }
    Voice *v = NULL; int live = 1;
    for (int i = 0; i < VOICES; i++) { Voice *q = &p->v[i]; if (!q->on) { if (!v) v = q; continue; } live++;
        if (q->ch == e->ch && !q->kill && ((r->group && q->r->group == r->group) || (!r->overlap && q->key == e->key && q->r == r))) q->kill = 1; }
    if (!v) { double low = 1e9; for (int i = 0; i < VOICES; i++) { double l = env_gain(&p->v[i].a) * p->v[i].amp; if (l < low) low = l, v = &p->v[i]; } drop(v); }
    if (live > p->st.peakvoices) p->st.peakvoices = live;
    p->st.played++; __sync_add_and_fetch(&s->refs, 1);
    *v = (Voice){ .on = 1, .ch = e->ch, .key = e->key, .r = r, .w = w, .hold = s, .cents = (e->key - r->unity) * 100.0 + r->fine, .left = e->dur, .gen = e->gen, .fresh = 1,
        .amp = (e->vel / 127.0) * (e->vel / 127.0) * pow(10, r->atten / 655360.0 / 20), .a = { &r->a.eg1, 0, 0 }, .p = { &r->a.eg2, 0, 0 } };
}
/* the step through a sample, as Windows' synthesizer works it out: whole cents, and two tables of 1/4096ths, always rounded down. Notes away from
 * their sample's own key come out up to 1.5 cents flat, and it's that which lets layered pads drift against each other as in the original. */
static double ratio(double cents) { int c = (int)floor(cents + 0.5), s = c >= 0 ? c / 100 : -((99 - c) / 100); return (double)(((int64_t)floor(exp2(s / 12.0) * 4096 + 1e-6) * (int64_t)floor(exp2((c - s * 100) / 1200.0) * 4096 + 1e-6)) >> 12) / 4096; }
static void voice(MPlayer *p, Voice *v, float *mix, int n)
{
    const MRegion *r = v->r; const MWave *w = v->w;
    if (v->a.stage < 3 && v->left <= 0) { env_off(&v->a); env_off(&v->p); }
    v->left -= n; env_step(&v->a, n, p->rate); env_step(&v->p, n, p->rate);
    if (v->kill) v->kill += n;
    double g = v->kill > p->rate / 125 ? 0 : env_gain(&v->a) * v->amp * p->vol[v->ch] * p->vol[v->ch] * p->expr[v->ch] * p->expr[v->ch] * HEADROOM * (v->kill ? 1 - v->kill * 125.0 / p->rate : 1);
    double pan = p->pan[v->ch] / 127 + r->a.pan / 2; if (pan < 0) pan = 0; if (pan > 1) pan = 1;
    float l1 = (float)(g * sqrt(1 - pan)), r1 = (float)(g * sqrt(pan)), l0 = v->fresh ? 0 : v->l, r0 = v->fresh ? 0 : v->rr;
    if (v->fresh && r->a.eg1.attack <= 0.001) l0 = l1, r0 = r1;                 /* a drum's first samples are its crack: no ramp */
    double step = ratio(v->cents + p->bend[v->ch] + (r->a.bend ? r->a.bend * v->p.v : 0) + 1200 * log2((double)w->rate / p->rate)), pos = v->pos;
    float dl = (l1 - l0) / n, dr = (r1 - r0) / n; int end = r->loop ? r->ls + r->ll : w->n - 1;
    for (int i = 0; i < n; i++) {
        if (pos >= end) { if (!r->loop) { drop(v); return; } pos = r->ls + fmod(pos - r->ls, r->ll); }
        int k = (int)pos, k2 = k + 1; if (r->loop && k2 >= end) k2 = r->ls;
        float f = (float)(pos - k), s = w->s[k] * (1 - f) + w->s[k2] * f;
        l0 += dl; r0 += dr; mix[2 * i] += s * l0; mix[2 * i + 1] += s * r0; pos += step;
    }
    v->pos = pos; v->l = l1; v->rr = r1; v->fresh = 0;
    if (v->kill > p->rate / 125 || (v->a.stage == 3 && v->a.v <= 0) || (v->a.stage == 2 && v->a.v <= 0)) drop(v);
}

static void event(MPlayer *p, const Ev *e)
{
    switch (e->kind) {
    case E_CUT: for (int i = 0; i < VOICES; i++) if (p->v[i].on && p->v[i].gen < e->gen) p->v[i].kill = 1;
        for (int c = 0; c < MCHANS; c++) if (p->bendback[c]) p->bend[c] = 0, p->bendback[c] = 0;     /* fall through */
    case E_FREE: mstyle_free(e->s); break;
    case E_BAND: for (int c = 0; c < MCHANS; c++) { const MChan *k = &e->s->ch[c]; if (k->used) { p->vol[c] = k->vol / 127.0; p->pan[c] = k->pan; } p->expr[c] = 1; p->bend[c] = 0; } break;
    case E_VOL: p->vol[e->ch] = e->v / 127; break; case E_EXPR: p->expr[e->ch] = e->v / 127; break; case E_PAN: p->pan[e->ch] = e->v; break;
    case E_BEND: p->bend[e->ch] = (e->v - 8192) / 8192 * 200; p->bendback[e->ch] = e->vel; break;
    default: note(p, e);
    }
}
void mp_render(MPlayer *p, int16_t *out, int frames)
{
    while (frames > 0) {
        if (!p->now.s && p->next.s) begin(p);
        int n = frames < BLOCK ? frames : BLOCK, guard = 0;
        while (p->now.s && guard++ < 64) {               /* the piece: everything due by now */
            if ((p->next.s || p->stopping) && p->pos >= p->at - 0.01) { if (p->next.s) begin(p); else end(p, 1); }
            else if (p->pos >= p->now.t.len - 0.01) {
                if (p->now.repeats-- <= 0) { end(p, 0); break; }
                if (p->next.s || p->stopping) { p->at -= p->pos; if (p->at < 0) p->at = 0; }
                p->pos = 0; groove_at(p); pattern(p);
            } else {
                double lim = p->pat1; for (int i = 0; i < p->now.t.ncmd; i++) if (p->now.t.cmd[i].t > p->pat0 + 0.5 && p->now.t.cmd[i].t < lim) { lim = p->now.t.cmd[i].t; break; }
                if (p->pos < lim - 0.01) break;
                groove_at(p); pattern(p);
            }
        }
        while (p->iev < p->nev && p->ev[p->iev].t < p->clock + 0.5) event(p, &p->ev[p->iev++]);
        if (p->iev < p->nev) { double f = ceil(p->ev[p->iev].t - 0.5 - p->clock); if (f < 1) f = 1; if (f < n) n = (int)f; }
        if (p->now.s) { double tk = tick(p), due = fmin(p->pat1, nextcmd(p)); if (p->next.s || p->stopping) due = fmin(due, p->at); double f = ceil((due - p->pos) * tk - 1e-3); if (f < 1) f = 1; if (f < n) n = (int)f; p->pos += n / tk; }
        p->clock += n;
        float mix[2 * BLOCK]; memset(mix, 0, sizeof mix);
        for (int i = 0; i < VOICES; i++) if (p->v[i].on) voice(p, &p->v[i], mix, n);
        for (int i = 0; i < n; i++) { p->gain += (p->master - p->gain) * 0.002; mix[2 * i] *= (float)p->gain; mix[2 * i + 1] *= (float)p->gain; }
        if (!p->dry) { reverb(p, mix, n); limiter(p, mix, n); }
        for (int i = 0; i < 2 * n; i++) { int y = (int)lrintf(mix[i]); if (y > 32767 || y < -32768) { p->st.clipped++; y = y > 0 ? 32767 : -32768; } if (abs(y) > p->st.peak) p->st.peak = abs(y); *out++ = (int16_t)y; }
        frames -= n;
    }
}
