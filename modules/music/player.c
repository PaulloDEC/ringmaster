#include "player.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define VOICES 96
#define BLOCK 64
#define HEADROOM 0.5                                     /* full-scale sample at full volume = half: up to 28 voices play at once */
typedef struct { double t; int order; uint8_t kind, ch, key, vel; double v; int dur; } Ev;     /* kinds below; t in ticks from the pattern's start */
enum { E_VOL, E_PAN, E_EXPR, E_BEND, E_NOTE };
typedef struct { const MEnv *e; double v; int stage; } Env;                                /* v: 0..1, 1 = loud; decay and release run on a dB scale */
typedef struct {
    int on, kill, ch, key; const MRegion *r; const MWave *w; MStyle *hold; double pos, cents, amp; Env a, p; double left; float l, rr; int fresh;
} Voice;
typedef struct { MStyle *s; MTemplate t; int repeats; int32_t start; int when; } Piece;
struct MPlayer {
    int rate, groove; uint32_t rnd;
    Piece now, next; int stopping;                       /* next.s: waiting for `at`; stopping: silence at `at` */
    double pos, at, pat0, pat1;                          /* ticks into the piece; the pattern on now runs from pat0 to pat1 */
    int grv; Ev *ev; int nev, cev, iev;
    double vol[MCHANS], expr[MCHANS], pan[MCHANS], bend[MCHANS]; uint8_t bendback[MCHANS];
    double master, gain; Voice v[VOICES]; MStats st;
};

static uint32_t rnd(MPlayer *p) { p->rnd ^= p->rnd << 13; p->rnd ^= p->rnd >> 17; p->rnd ^= p->rnd << 5; return p->rnd; }
static int pick(MPlayer *p, int n) { return n > 1 ? (int)((rnd(p) >> 4) % (uint32_t)n) : 0; }

MPlayer *mp_new(int rate, uint32_t seed)
{
    MPlayer *p = calloc(1, sizeof *p); if (!p) return NULL;
    p->rate = rate; p->rnd = seed ? seed : 1; p->master = p->gain = 1; p->grv = 1;
    for (int c = 0; c < MCHANS; c++) p->vol[c] = p->expr[c] = 1, p->pan[c] = 64;
    return p;
}
static void drop(Voice *v) { v->on = 0; mstyle_free(v->hold); v->hold = NULL; }
void mp_free(MPlayer *p)
{
    if (!p) return;
    for (int i = 0; i < VOICES; i++) if (p->v[i].on) drop(&p->v[i]);
    mstyle_free(p->now.s); mstyle_free(p->next.s); free(p->ev); free(p);
}
const MStats *mp_stats(const MPlayer *p) { return &p->st; }
int mp_playing(const MPlayer *p, const MStyle *s) { return s ? (p->now.s == s && !(p->stopping && !p->next.s)) || p->next.s == s : p->now.s || p->next.s; }
int32_t mp_position(const MPlayer *p) { return p->now.s ? (int32_t)p->pos : -1; }
void mp_volume(MPlayer *p, int hdb) { p->master = hdb <= -9600 ? 0 : pow(10, hdb / 2000.0); }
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
static void add(MPlayer *p, Ev e)
{
    if (p->nev == p->cev) { int c = p->cev * 2 + 1024; Ev *q = realloc(p->ev, c * sizeof *q); if (!q) return; p->ev = q; p->cev = c; }
    e.order = p->nev; if (e.t < 0) e.t = 0;
    p->ev[p->nev++] = e;
}
static int before(const void *a, const void *b)
{
    const Ev *x = a, *y = b;
    if (x->t != y->t) return x->t < y->t ? -1 : 1;
    if ((x->kind == E_NOTE) != (y->kind == E_NOTE)) return x->kind == E_NOTE ? 1 : -1;      /* controllers first, then the notes that need them */
    return x->order - y->order;
}
static int spread(int r) { return r <= 190 ? r : r <= 212 ? (r - 190) * 5 + 190 : r <= 232 ? (r - 212) * 10 + 300 : (r - 232) * 50 + 500; }    /* DirectMusic's packed ranges, in ticks */
static int vary(MPlayer *p, int range) { return range > 0 ? pick(p, range + 1) - range / 2 : 0; }
static void curve(MPlayer *p, const MCurve *c, int ch, double t)
{
    static const uint8_t kinds[12] = { [7] = E_VOL, [10] = E_PAN, [11] = E_EXPR };
    int kind = c->type == 3 ? E_BEND : kinds[c->cc]; Ev e = { .t = t, .kind = (uint8_t)kind, .ch = (uint8_t)ch, .v = c->to, .vel = c->flags & 1 };
    if (c->shape != 1 && c->dur > 0) for (int i = 0, n = c->dur / 12 + 1; i < n; i++) {
        double x = (double)i / n, y = c->shape == 0 ? x : c->shape == 2 ? x * x : c->shape == 3 ? sqrt(x) : (1 - cos(x * M_PI)) / 2;
        Ev q = e; q.t = t + x * c->dur; q.v = c->from + y * (c->to - c->from); add(p, q);
    }
    if (c->shape != 1 && c->dur > 0) e.t = t + c->dur;
    add(p, e);
}
static void pattern(MPlayer *p)
{
    MStyle *s = p->now.s; int g = p->grv + p->groove, fit[256], n = 0;
    if (g < 1) g = 1; if (g > 100) g = 100;
    for (int i = 0; i < s->npat && n < 256; i++) if (g >= s->pat[i].g0 && g <= s->pat[i].g1) fit[n++] = i;
    if (!n) for (int i = 0; i < s->npat && n < 256; i++) if (s->pat[i].g0 != 255) fit[n++] = i;
    p->nev = p->iev = 0; p->pat0 = p->pos; p->pat1 = p->pos + p->now.t.len; if (!n) return;
    const MPattern *q = &s->pat[fit[pick(p, n)]]; p->pat1 = p->pos + q->len; p->st.patterns++;
    for (int i = 0; i < q->np; i++) {
        const MPart *a = &s->part[q->p[i].part]; int ch = q->p[i].ch, k = 0, var = 0; if (a->len <= 0) continue;
        for (int b = 0; b < 32; b++) k += a->valid >> b & 1;
        if (!k) continue;
        for (int w = pick(p, k), b = 0; b < 32; b++) if ((a->valid >> b & 1) && !w--) { var = b; break; }
        for (int32_t o = 0; o < q->len; o += a->len) {
            for (int j = 0; j < a->nc; j++) if ((a->c[j].vars >> var & 1) && o + a->c[j].t < q->len) curve(p, &a->c[j], ch, o + a->c[j].t);
            for (int j = 0; j < a->nn; j++) if ((a->n[j].vars >> var & 1) && o + a->n[j].t < q->len) {
                const MNote *m = &a->n[j]; int vel = m->vel + vary(p, m->velrange), key = mnote_key(m->value, m->mode);
                Ev e = { .t = o + m->t + vary(p, spread(m->timerange)), .kind = E_NOTE, .ch = (uint8_t)ch, .dur = m->dur + vary(p, spread(m->durrange)) };
                key += s->ch[ch].tr; if (key < 0 || key > 127) continue;
                e.key = (uint8_t)key; e.vel = (uint8_t)(vel < 1 ? 1 : vel > 127 ? 127 : vel); if (e.dur < 1) e.dur = 1;
                add(p, e);
            }
        }
    }
    qsort(p->ev, p->nev, sizeof *p->ev, before);
}
static double tick(const MPlayer *p) { return p->rate * 60.0 / p->now.s->tempo / MTICKS; }         /* frames to a tick */
/* the piece's next command: the first after `pos`, or its end */
static double nextcmd(const MPlayer *p) { for (int i = 0; i < p->now.t.ncmd; i++) if (p->now.t.cmd[i].t > p->pos + 0.5) return p->now.t.cmd[i].t; return p->now.t.len; }
static void groove_at(MPlayer *p) { for (int i = 0; i < p->now.t.ncmd; i++) if (p->now.t.cmd[i].t <= p->pos + 0.5) p->grv = p->now.t.cmd[i].groove; }
static void silence(MPlayer *p)
{
    for (int i = 0; i < VOICES; i++) p->v[i].left = 0;
    for (int c = 0; c < MCHANS; c++) if (p->bendback[c]) p->bend[c] = 0, p->bendback[c] = 0;
    p->nev = p->iev = 0;
}
static void begin(MPlayer *p)
{
    if (p->now.s) { silence(p); mstyle_free(p->now.s); }
    p->now = p->next; p->next.s = NULL; p->stopping = 0; p->pos = 0; p->grv = 1;
    for (int c = 0; c < MCHANS; c++) { const MChan *k = &p->now.s->ch[c]; if (k->used) { p->vol[c] = k->vol / 127.0; p->pan[c] = k->pan; } p->expr[c] = 1; p->bend[c] = 0; }
    int32_t skip = p->now.start; groove_at(p); pattern(p);
    while (skip > 0) {                                   /* taken up again after a pause: controllers up to here count, notes don't */
        double e = fmin(p->pat1, nextcmd(p)); if (e > skip) e = skip;
        while (p->iev < p->nev && p->pat0 + p->ev[p->iev].t < e) { Ev *x = &p->ev[p->iev++]; if (x->kind == E_VOL) p->vol[x->ch] = x->v / 127; if (x->kind == E_BEND) p->bend[x->ch] = (x->v - 8192) / 8192 * 200; }
        p->pos = e; if (e >= skip) break;
        groove_at(p); pattern(p);
    }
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
    MStyle *s = p->now.s; MInst *in = s->ch[e->ch].inst; MBank *b = s->ch[e->ch].bank;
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
    *v = (Voice){ .on = 1, .ch = e->ch, .key = e->key, .r = r, .w = w, .hold = s, .cents = (e->key - r->unity) * 100.0 + r->fine, .left = e->dur * tick(p), .fresh = 1,
        .amp = (e->vel / 127.0) * (e->vel / 127.0) * pow(10, r->atten / 655360.0 / 20), .a = { &r->a.eg1, 0, 0 }, .p = { &r->a.eg2, 0, 0 } };
}
static void voice(MPlayer *p, Voice *v, float *mix, int n)
{
    const MRegion *r = v->r; const MWave *w = v->w;
    if (v->a.stage < 3 && v->left <= 0) { env_off(&v->a); env_off(&v->p); }
    v->left -= n; env_step(&v->a, n, p->rate); env_step(&v->p, n, p->rate);
    double g = v->kill ? 0 : env_gain(&v->a) * v->amp * p->vol[v->ch] * p->vol[v->ch] * p->expr[v->ch] * p->expr[v->ch] * HEADROOM;
    double pan = p->pan[v->ch] / 127 + r->a.pan / 2; if (pan < 0) pan = 0; if (pan > 1) pan = 1;
    float l1 = (float)(g * sqrt(1 - pan)), r1 = (float)(g * sqrt(pan)), l0 = v->fresh ? 0 : v->l, r0 = v->fresh ? 0 : v->rr;
    if (v->fresh && r->a.eg1.attack <= 0.001) l0 = l1, r0 = r1;                 /* a drum's first samples are its crack: no ramp */
    double step = exp2((v->cents + p->bend[v->ch] + (r->a.bend ? r->a.bend * v->p.v : 0)) / 1200) * w->rate / p->rate, pos = v->pos;
    float dl = (l1 - l0) / n, dr = (r1 - r0) / n; int end = r->loop ? r->ls + r->ll : w->n - 1;
    for (int i = 0; i < n; i++) {
        if (pos >= end) { if (!r->loop) { drop(v); return; } pos = r->ls + fmod(pos - r->ls, r->ll); }
        int k = (int)pos, k2 = k + 1; if (r->loop && k2 >= end) k2 = r->ls;
        float f = (float)(pos - k), s = w->s[k] * (1 - f) + w->s[k2] * f;
        l0 += dl; r0 += dr; mix[2 * i] += s * l0; mix[2 * i + 1] += s * r0; pos += step;
    }
    v->pos = pos; v->l = l1; v->rr = r1; v->fresh = 0;
    if (v->kill || (v->a.stage == 3 && v->a.v <= 0) || (v->a.stage == 2 && v->a.v <= 0)) drop(v);
}

void mp_render(MPlayer *p, int16_t *out, int frames)
{
    while (frames > 0) {
        if (!p->now.s && p->next.s) begin(p);
        int n = frames < BLOCK ? frames : BLOCK;
        if (p->now.s) {
            double tk = tick(p); int guard = 0;
            while (p->now.s && guard++ < 64) {           /* everything due by now */
                if ((p->next.s || p->stopping) && p->pos >= p->at - 0.01) {
                    if (p->next.s) begin(p); else { silence(p); mstyle_free(p->now.s); p->now.s = NULL; p->stopping = 0; }
                    if (p->now.s) tk = tick(p);
                } else if (p->pos >= p->now.t.len - 0.01) {
                    if (p->now.repeats-- <= 0) { silence(p); mstyle_free(p->now.s); p->now.s = NULL; p->stopping = 0; break; }
                    if (p->next.s || p->stopping) { p->at -= p->pos; if (p->at < 0) p->at = 0; }
                    p->pos = 0; groove_at(p); pattern(p);
                } else {
                    double lim = p->pat1; for (int i = 0; i < p->now.t.ncmd; i++) if (p->now.t.cmd[i].t > p->pat0 + 0.5 && p->now.t.cmd[i].t < lim) { lim = p->now.t.cmd[i].t; break; }
                    if (p->pos < lim - 0.01) break;
                    groove_at(p); pattern(p);
                }
            }
            if (p->now.s) {
                while (p->iev < p->nev && p->pat0 + p->ev[p->iev].t <= p->pos + 0.01) {
                    const Ev *e = &p->ev[p->iev++];
                    switch (e->kind) {
                    case E_VOL: p->vol[e->ch] = e->v / 127; break; case E_EXPR: p->expr[e->ch] = e->v / 127; break; case E_PAN: p->pan[e->ch] = e->v; break;
                    case E_BEND: p->bend[e->ch] = (e->v - 8192) / 8192 * 200; p->bendback[e->ch] = e->vel; break;
                    default: note(p, e);
                    }
                }
                double due = fmin(p->pat1, nextcmd(p)); if (p->next.s || p->stopping) due = fmin(due, p->at);
                if (p->iev < p->nev) due = fmin(due, p->pat0 + p->ev[p->iev].t);
                double f = ceil((due - p->pos) * tk); if (f < 1) f = 1; if (f < n) n = (int)f;
                p->pos += n / tk;
            }
        }
        float mix[2 * BLOCK]; memset(mix, 0, sizeof mix);
        for (int i = 0; i < VOICES; i++) if (p->v[i].on) voice(p, &p->v[i], mix, n);
        for (int i = 0; i < n; i++) {
            p->gain += (p->master - p->gain) * 0.002;
            for (int c = 0; c < 2; c++) { float x = mix[2 * i + c] * (float)p->gain; int y = (int)lrintf(x); if (y > 32767 || y < -32768) { p->st.clipped++; y = y > 0 ? 32767 : -32768; } if (abs(y) > p->st.peak) p->st.peak = abs(y); *out++ = (int16_t)y; }
        }
        frames -= n;
    }
}
