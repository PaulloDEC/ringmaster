#include "musicfile.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

static uint32_t r4(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static uint16_t r2(const uint8_t *p) { uint16_t v; memcpy(&v, p, 2); return v; }

/* chunks of a RIFF file; LIST and RIFF go by their form type */
typedef struct { char id[5]; const uint8_t *d; uint32_t n; const uint8_t *at, *end; } Ck;
static int next(Ck *c)
{
    if (!c->at || c->end - c->at < 8) return 0;
    uint32_t n = r4(c->at + 4), room = (uint32_t)(c->end - c->at - 8); const uint8_t *d = c->at + 8;
    if (n > room) n = room;
    memcpy(c->id, c->at, 4); c->id[4] = 0;
    c->at = d + n + (n < room ? n & 1 : 0);
    if (!strcmp(c->id, "LIST") || !strcmp(c->id, "RIFF")) { if (n < 4) { c->id[0] = 0; n = 0; } else { memcpy(c->id, d, 4); d += 4; n -= 4; } }
    c->d = d; c->n = n;
    return 1;
}
#define EACH(c, a, len) for (Ck c = { .at = (a), .end = (a) + (len) }; next(&c); )
#define IS(c, s) (!strcmp((c).id, s))
static int count(const uint8_t *d, uint32_t n, const char *id) { int k = 0; EACH(c, d, n) k += !strcmp(c.id, id); return k; }

/* ---- sample banks */
static double cents(int32_t s) { return s == INT32_MIN ? 0 : pow(2, s / (1200.0 * 65536)); }
static void articulation(const uint8_t *d, uint32_t n, MArt *a)
{
    if (n < 8) return;
    uint32_t h = r4(d), k = r4(d + 4);
    for (uint32_t i = 0; i < k && h + 12 * (i + 1) <= n; i++) {
        const uint8_t *q = d + h + 12 * i; int src = r2(q), ctl = r2(q + 2), dst = r2(q + 4); int32_t v = (int32_t)r4(q + 8);
        if (ctl) continue;
        if (src == 5 && dst == 3) a->bend = v / 65536.0;
        if (src) continue;                              /* the banks connect nothing else: no vibrato, no velocity to attack */
        switch (dst) {
        case 0x206: a->eg1.attack = cents(v); break; case 0x207: a->eg1.decay = cents(v); break;
        case 0x209: a->eg1.release = cents(v); break; case 0x20A: a->eg1.sustain = v / 65536000.0; break;
        case 0x30A: a->eg2.attack = cents(v); break; case 0x30B: a->eg2.decay = cents(v); break;
        case 0x30D: a->eg2.release = cents(v); break; case 0x30E: a->eg2.sustain = v / 65536000.0; break;
        case 4: a->pan = v / 65536.0 / 500; break;
        }
    }
}
typedef struct { int set, unity, fine, atten, loop, ls, ll; } Smp;
static void wsmp(const uint8_t *d, uint32_t n, Smp *s)
{
    if (n < 20) return;
    s->set = 1; s->unity = r2(d + 4); s->fine = (int16_t)r2(d + 6); s->atten = (int32_t)r4(d + 8); s->loop = 0;
    uint32_t h = r4(d); if (r4(d + 16) && h + 16 <= n) { s->loop = 1; s->ls = (int)r4(d + h + 8); s->ll = (int)r4(d + h + 12); }
}
/* IMA ADPCM, mono (3 samples in the whole game) */
static void adpcm(MWave *w, const uint8_t *d, uint32_t n, int align)
{
    static const int idx[16] = { -1, -1, -1, -1, 2, 4, 6, 8, -1, -1, -1, -1, 2, 4, 6, 8 };
    static const int step[89] = { 7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767 };
    if (align < 8) return;
    int16_t *o = w->own = malloc((size_t)(n / align + 1) * (align * 2) * 2); if (!o) return;
    int k = 0;
    for (uint32_t b = 0; b + 4 <= n; b += align) {
        int p = (int16_t)r2(d + b), i = d[b + 2]; if (i > 88) i = 88; o[k++] = (int16_t)p;
        for (uint32_t x = b + 4; x < b + align && x < n; x++) for (int h = 0; h < 2; h++) {
            int c = h ? d[x] >> 4 : d[x] & 15, s = step[i], v = s >> 3; if (c & 1) v += s >> 2; if (c & 2) v += s >> 1; if (c & 4) v += s;
            p += c & 8 ? -v : v; if (p > 32767) p = 32767; if (p < -32768) p = -32768; o[k++] = (int16_t)p;
            i += idx[c]; if (i < 0) i = 0; if (i > 88) i = 88;
        }
    }
    w->s = o; w->n = k;
}
MInst *mbank_find(MBank *b, uint32_t patch) { for (int i = 0; b && i < b->ni; i++) if (b->i[i].patch == patch) return &b->i[i]; return NULL; }
void mbank_free(MBank *b)
{
    if (!b || __sync_sub_and_fetch(&b->refs, 1) > 0) return;
    for (int i = 0; i < b->nw; i++) free(b->w[i].own);
    for (int i = 0; i < b->ni; i++) free(b->i[i].r);
    free(b->w); free(b->i); free(b->data); free(b);
}
MBank *mbank_parse(uint8_t *data, long n)
{
    MBank *b = calloc(1, sizeof *b); if (!b) { free(data); return NULL; }
    b->refs = 1; b->data = data;
    Ck R = { .at = data, .end = data + n }; if (!next(&R) || !IS(R, "DLS ")) { mbank_free(b); return NULL; }
    const uint8_t *pool = NULL; uint32_t npool = 0, cues = 0; Smp *ws = NULL; int32_t *cue = NULL;
    EACH(c, R.d, R.n) {
        if (IS(c, "ptbl") && c.n >= 8) { pool = c.d + r4(c.d); cues = r4(c.d + 4); if (r4(c.d) > c.n || cues > (c.n - r4(c.d)) / 4) cues = 0; }
        if (IS(c, "wvpl")) { npool = count(c.d, c.n, "wave"); }
    }
    b->w = calloc(npool + 1, sizeof *b->w); ws = calloc(npool + 1, sizeof *ws); cue = malloc((cues + 1) * sizeof *cue);
    if (!b->w || !ws || !cue) { free(ws); free(cue); mbank_free(b); return NULL; }
    for (uint32_t i = 0; i < cues; i++) cue[i] = -1;
    EACH(c, R.d, R.n) if (IS(c, "wvpl")) EACH(w, c.d, c.n) if (IS(w, "wave")) {
        MWave *v = &b->w[b->nw]; int tag = 0, bits = 0, chn = 0, align = 0; const uint8_t *d = NULL; uint32_t dn = 0;
        EACH(x, w.d, w.n) {
            if (IS(x, "fmt ") && x.n >= 16) { tag = r2(x.d); chn = r2(x.d + 2); v->rate = (int)r4(x.d + 4); align = r2(x.d + 12); bits = r2(x.d + 14); }
            if (IS(x, "data")) { d = x.d; dn = x.n; }
            if (IS(x, "wsmp")) wsmp(x.d, x.n, &ws[b->nw]);
        }
        if (d && chn == 1 && tag == 1 && bits == 16) { v->n = (int)(dn / 2); if ((uintptr_t)d & 1) { v->own = malloc(dn + 2); if (v->own) memcpy(v->own, d, dn); v->s = v->own; } else v->s = (const int16_t *)d; }
        else if (d && chn == 1 && tag == 1 && bits == 8) { v->own = malloc(dn * 2 + 2); if (v->own) for (uint32_t i = 0; i < dn; i++) v->own[i] = (int16_t)((d[i] - 128) << 8); v->s = v->own; v->n = (int)dn; }
        else if (d && chn == 1 && tag == 17) adpcm(v, d, dn, align);
        if (!v->s) v->n = 0;
        uint32_t at = (uint32_t)(w.d - 12 - c.d);       /* the pool table counts from the first wave's own header */
        for (uint32_t i = 0; i < cues; i++) if (r4(pool + 4 * i) == at) cue[i] = b->nw;
        b->nw++;
    }
    EACH(c, R.d, R.n) if (IS(c, "lins")) {
        b->i = calloc(count(c.d, c.n, "ins ") + 1, sizeof *b->i); if (!b->i) break;
        EACH(k, c.d, c.n) if (IS(k, "ins ")) {
            MInst *q = &b->i[b->ni++]; MArt a = { { 0, 0, 1, 0 }, { 0, 0, 1, 0 }, 0, 0 }; const uint8_t *rl = NULL; uint32_t rn = 0;
            EACH(x, k.d, k.n) {
                if (IS(x, "insh") && x.n >= 12) { uint32_t bk = r4(x.d + 4); q->patch = (bk & 0x80000000u) | (bk & 0x7F00) << 8 | (bk & 0x7F) << 8 | (r4(x.d + 8) & 0x7F); }
                if (IS(x, "lart")) EACH(y, x.d, x.n) if (IS(y, "art1")) articulation(y.d, y.n, &a);
                if (IS(x, "lrgn")) { rl = x.d; rn = x.n; }
            }
            if (!rl) continue;
            q->r = calloc(count(rl, rn, "rgn ") + 1, sizeof *q->r); if (!q->r) continue;
            EACH(g, rl, rn) if (IS(g, "rgn ")) {
                MRegion *r = &q->r[q->nr]; Smp s = { 0 }; int link = -1; r->a = a;
                EACH(y, g.d, g.n) {
                    if (IS(y, "rgnh") && y.n >= 12) { r->k0 = r2(y.d); r->k1 = r2(y.d + 2); r->overlap = r2(y.d + 8) & 1; r->group = r2(y.d + 10); }
                    if (IS(y, "wlnk") && y.n >= 12) link = (int)r4(y.d + 8);
                    if (IS(y, "wsmp")) wsmp(y.d, y.n, &s);
                    if (IS(y, "lart")) EACH(z, y.d, y.n) if (IS(z, "art1")) articulation(z.d, z.n, &r->a);
                }
                r->wave = link >= 0 && (uint32_t)link < cues ? cue[link] : -1;
                if (r->wave < 0) { r->wave = 0; r->k0 = 1; r->k1 = 0; }                /* no sample: never matches a key */
                if (!s.set) s = ws[r->wave];
                if (!s.set) s.unity = 60;
                MWave *v = &b->w[r->wave]; if (s.loop && (s.ls < 0 || s.ll < 2 || s.ls + s.ll > v->n)) { if (s.ls >= 0 && s.ls + 2 < v->n) s.ll = v->n - s.ls; else s.loop = 0; }
                r->unity = s.unity; r->fine = s.fine; r->atten = s.atten; r->loop = s.loop; r->ls = s.ls; r->ll = s.ll; q->nr++;
            }
        }
    }
    free(ws); free(cue);
    if (!b->ni) { mbank_free(b); return NULL; }
    return b;
}

/* ---- styles */
int mnote_key(int v, int mode)
{
    static const int scale[7] = { 0, 2, 4, 5, 7, 9, 11 }, inscale[4] = { 0, 2, 4, 6 };
    if (!mode) return v;
    int cp = v >> 8 & 15, sp = v >> 4 & 15, ac = v & 15; if (ac > 7) ac -= 16;
    int i = inscale[cp & 3] + sp;
    return (v >> 12) * 12 + (cp >> 2) * 12 + scale[i % 7] + i / 7 * 12 + ac;
}
void mstyle_free(MStyle *s)
{
    if (!s || __sync_sub_and_fetch(&s->refs, 1) > 0) return;
    for (int i = 0; i < s->np; i++) { free(s->part[i].n); free(s->part[i].c); }
    for (int i = 0; i < MCHANS; i++) mbank_free(s->ch[i].bank);
    free(s->part); free(s->pat); free(s);
}
static int bar_ticks(const uint8_t *ts) { return ts[1] ? MTICKS * 4 * ts[0] / ts[1] : 0; }
MStyle *mstyle_parse(const uint8_t *data, long n)
{
    Ck R = { .at = data, .end = data + n }; if (!next(&R) || !IS(R, "DMST")) return NULL;
    MStyle *s = calloc(1, sizeof *s); if (!s) return NULL;
    s->refs = 1; s->tempo = 120; s->bar = MTICKS * 4;
    s->part = calloc(count(R.d, R.n, "part") + 1, sizeof *s->part); s->pat = calloc(count(R.d, R.n, "pttn") + 1, sizeof *s->pat);
    if (!s->part || !s->pat) { mstyle_free(s); return NULL; }
    EACH(c, R.d, R.n) {
        if (IS(c, "styh") && c.n >= 12) { double t; memcpy(&t, c.d + c.n - 8, 8); if (t > 1 && t < 1000) s->tempo = t; if (bar_ticks(c.d)) s->bar = bar_ticks(c.d); }
        if (IS(c, "part")) {
            MPart *q = &s->part[s->np++]; int mode = 0, grid = MTICKS / 4;
            EACH(x, c.d, c.n) if (IS(x, "prth") && x.n >= 151) {
                int per = r2(x.d + 2); grid = x.d[1] && per ? MTICKS * 4 / x.d[1] / per : grid;
                q->len = r2(x.d + 148) * bar_ticks(x.d); mode = x.d[150]; memcpy(q->id, x.d + 132, 16);
                /* one word for each variation: for which chords it may be picked. Only a scale flag left: switched off */
                for (int i = 0; i < 32; i++) if (r4(x.d + 4 + 4 * i) & 0x0FFFFFFF) q->valid |= 1u << i;
            }
            EACH(x, c.d, c.n) {
                uint32_t rs = x.n >= 4 ? r4(x.d) : 0, k = rs ? (x.n - 4) / rs : 0; const uint8_t *d = x.d + 4;
                if (IS(x, "note") && rs >= 22 && !q->n && (q->n = calloc(k + 1, sizeof *q->n))) for (; k; k--, d += rs) {
                    MNote *m = &q->n[q->nn++]; m->t = (int32_t)r4(d) * grid + (int16_t)r2(d + 12); m->vars = r4(d + 4); m->dur = (int32_t)r4(d + 8); m->value = r2(d + 14);
                    m->vel = d[16]; m->timerange = d[17]; m->durrange = d[18]; m->velrange = d[19]; m->mode = d[21] == 16 ? (uint8_t)mode : d[21]; }
                if (IS(x, "crve") && rs >= 28 && !q->c && (q->c = calloc(k + 1, sizeof *q->c))) for (; k; k--, d += rs) {
                    if (d[24] != 3 && !(d[24] == 4 && (d[26] == 7 || d[26] == 10 || d[26] == 11))) continue;      /* pressure and modulation move nothing in these banks */
                    MCurve *m = &q->c[q->nc++]; m->t = (int32_t)r4(d) * grid + (int16_t)r2(d + 16); m->vars = r4(d + 4); m->dur = (int32_t)r4(d + 8); m->reset = (int32_t)r4(d + 12);
                    m->from = (int16_t)r2(d + 18); m->to = (int16_t)r2(d + 20); m->rest = (int16_t)r2(d + 22); m->type = d[24]; m->shape = d[25]; m->cc = d[26]; m->flags = d[27]; }
            }
        }
        if (IS(c, "DMBD")) EACH(l, c.d, c.n) if (IS(l, "lbil")) EACH(k, l.d, l.n) if (IS(k, "lbin")) {
            MChan *q = NULL;
            EACH(x, k.d, k.n) if (IS(x, "bins") && x.n >= 36 && r4(x.d + 24) < MCHANS) {
                q = &s->ch[r4(x.d + 24)]; memset(q, 0, sizeof *q); q->used = 1; q->patch = r4(x.d); q->flags = r4(x.d + 28);
                q->pan = q->flags & MB_PAN ? x.d[32] : 64; q->vol = q->flags & MB_VOL ? x.d[33] : 100; q->tr = q->flags & MB_TRANS ? (int16_t)r2(x.d + 34) : 0; }
            if (q) EACH(x, k.d, k.n) if (IS(x, "DMRF")) EACH(y, x.d, x.n) if (IS(y, "file")) { int i = 0; for (; i < 63 && 2 * i + 1 < (int)y.n && y.d[2 * i]; i++) q->file[i] = (char)y.d[2 * i]; q->file[i] = 0; }
        }
    }
    EACH(c, R.d, R.n) if (IS(c, "pttn")) {
        MPattern *q = &s->pat[s->npat++];
        EACH(x, c.d, c.n) {
            if (IS(x, "ptnh") && x.n >= 10) { q->g0 = x.d[4]; q->g1 = x.d[5]; q->bars = r2(x.d + 8); q->len = q->bars * bar_ticks(x.d); if (r2(x.d + 6)) q->g0 = 255; }   /* fills and the like: never asked for */
            if (IS(x, "pref")) EACH(y, x.d, x.n) if (IS(y, "prfc") && y.n >= 18 && q->np < 64 && r2(y.d + 16) < MCHANS)
                for (int i = 0; i < s->np; i++) if (!memcmp(s->part[i].id, y.d, 16)) { q->p[q->np].part = i; q->p[q->np++].ch = r2(y.d + 16); break; }
        }
        if (q->len <= 0) s->npat--;
    }
    if (!s->npat) { mstyle_free(s); return NULL; }
    return s;
}
int mtemplate_parse(const uint8_t *data, long n, MTemplate *t)
{
    memset(t, 0, sizeof *t);
    Ck R = { .at = data, .end = data + n }; if (!next(&R) || !IS(R, "DMSG")) return 0;
    EACH(c, R.d, R.n) {
        if (IS(c, "segh") && c.n >= 8) t->len = (int32_t)r4(c.d + 4);
        if (IS(c, "trkl")) EACH(k, c.d, c.n) if (IS(k, "DMTK")) EACH(x, k.d, k.n) if (IS(x, "cmnd") && x.n >= 4) {
            uint32_t rs = r4(x.d); if (rs < 9) continue;
            for (uint32_t o = 4; o + rs <= x.n && t->ncmd < 32; o += rs) if (!x.d[o + 7]) { t->cmd[t->ncmd].t = (int32_t)r4(x.d + o); t->cmd[t->ncmd++].groove = x.d[o + 8]; }
        }
    }
    return t->len > 0;
}
