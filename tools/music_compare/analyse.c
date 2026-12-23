#include "../../modules/music/player.c"
#include "analyse.h"

void log_add(Log *l, LogEv e) { if (l->n == l->cap) l->e = realloc(l->e, (l->cap = l->cap * 2 + 1024) * sizeof *l->e); l->e[l->n++] = e; }

void replay(MStyle *s, const Log *l, int solo, double stop, int dry, int16_t *out, int frames)
{
    MPlayer *p = mp_new(CMP_RATE, 1); if (dry) mp_dry(p);
    double tk = CMP_RATE * 60.0 / s->tempo / MTICKS, base = -LEAD * CMP_RATE;
    add(p, (Ev){ .kind = E_BAND, .s = s }, base, tk); int32_t lead = 0; for (int i = 0; i < l->n; i++) if (l->e[i].kind == L_NOTE && l->e[i].t < lead) lead = l->e[i].t;      /* notes from before the bar line: everything waits for the first */
    for (int i = 0; i < l->n; i++) { const LogEv *e = &l->e[i]; if (e->ch < 0 || e->ch >= MCHANS || (solo >= 0 && e->ch != solo)) continue; double t = e->t - lead;
        if (e->kind == L_NOTE) add(p, (Ev){ .t = t, .kind = E_NOTE, .ch = (uint8_t)e->ch, .key = (uint8_t)(e->key + s->ch[e->ch].tr), .vel = (uint8_t)e->vel, .dur = e->dur > 0 ? e->dur : 1, .s = s }, base, tk);
        if (e->kind == L_CURVE && (e->type == 3 || (e->type == 4 && (e->c == 7 || e->c == 10 || e->c == 11)))) { MCurve c = { .dur = e->dur, .from = (int16_t)e->a, .to = (int16_t)e->b, .type = (uint8_t)e->type, .shape = (uint8_t)e->shape, .cc = (uint8_t)e->c, .flags = (uint8_t)e->flags }; curve(p, &c, e->ch, t, base, tk); }
        if (e->kind == L_CONTROL && (e->a & 0xF0) == 0xB0 && (e->b == 7 || e->b == 10 || e->b == 11)) add(p, (Ev){ .t = t, .kind = e->b == 7 ? E_VOL : e->b == 10 ? E_PAN : E_EXPR, .ch = (uint8_t)e->ch, .v = e->c }, base, tk);
        if (e->kind == L_CONTROL && (e->a & 0xF0) == 0xE0) add(p, (Ev){ .t = t, .kind = E_BEND, .ch = (uint8_t)e->ch, .v = e->c * 128 + e->b }, base, tk);
    }
    if (stop > 0) { p->gen++; __sync_add_and_fetch(&s->refs, 1); add(p, (Ev){ .kind = E_CUT, .s = s, .t = stop / tk - lead }, base, tk); for (int i = 0; i < p->nev; i++) if (p->ev[i].kind == E_NOTE) p->ev[i].gen = 0; }
    sorted(p);
    for (int i = 0; i < frames; i += 441) mp_render(p, out + 2 * i, frames - i < 441 ? frames - i : 441);
    mp_free(p);
}

/* ---- notes */
void check_notes(const MStyle *s, const MTemplate *t, const Log *l, double seconds, Result *r, FILE *f)
{
    double last = seconds * s->tempo / 60 * MTICKS; uint8_t *used = calloc(l->n + 1, 1); r->blocks = r->foreign = r->missing = r->odd = r->notes = 0;
    for (int i = 0; i < l->n; i++) r->notes += l->e[i].kind == L_NOTE && l->e[i].t < last;
    fprintf(f, "NOTES\n");
    for (double b0 = 0; b0 < last && r->blocks < 64;) {
        double in = fmod(b0, t->len), room = t->len - in; for (int i = 0; i < t->ncmd; i++) if (t->cmd[i].t > in + 0.5) { room = t->cmd[i].t - in; break; }
        int bestp = -1, bestscore = -1000000, bmiss = 0, bodd = 0; uint8_t *bused = malloc(l->n + 1); char line[400], bline[400] = "";
        for (int q = 0; q < s->npat; q++) {
            const MPattern *P = &s->pat[q]; double len = fmin(P->len, room); uint8_t *u = malloc(l->n + 1); memcpy(u, used, l->n); int hit = 0, miss = 0, odd = 0, at = 0; line[0] = 0;
            for (int k = 0; k < P->np; k++) {
                const MPart *a = &s->part[P->p[k].part]; int ch = P->p[k].ch, bv = -1, bh = 0, bm = 0, bo = 0; double bs = -1e9; if (a->len <= 0 || !a->nn) continue; uint8_t *bu = malloc(l->n + 1);
                for (int v = 0; v < 32; v++) if (a->valid >> v & 1) {
                    uint8_t *w = malloc(l->n + 1); memcpy(w, u, l->n); int h = 0, m = 0, o = 0;
                    for (int32_t g = 0; g < len; g += a->len) for (int j = 0; j < a->nn; j++) { const MNote *n = &a->n[j]; double tt = g + n->t; if (!(n->vars >> v & 1) || tt >= len || b0 + tt >= last - 100) continue;
                        int key = mnote_key(n->value, n->mode), tol = spread(n->timerange) / 2 + 3, found = 0;
                        for (int i = 0, pass = 0; i < l->n || !pass++; i++) { if (i >= l->n) i = 0; const LogEv *e = &l->e[i]; if (w[i] || e->kind != L_NOTE || e->ch != ch || (!pass && abs(e->vel - n->vel) > n->velrange / 2 + 1) || e->key != key || (fabs(e->t - b0 - tt) > tol && !(tt < 0 && fabs(e->t - b0) <= tol))) continue;      /* written before the bar line: at the very start it can only come on it */
                            w[i] = 1; found = 1; if (abs(e->vel - n->vel) > n->velrange / 2 + 1 || (abs(e->dur - n->dur) > spread(n->durrange) / 2 + 3 && e->t + e->dur < last - 5)) o++; break; }
                        if (found) h++; else m++; }
                    if (2 * (h - m) - (o > 0) - o * 0.01 > bs) { bs = 2 * (h - m) - (o > 0) - o * 0.01; bv = v; bh = h; bm = m; bo = o; memcpy(bu, w, l->n); } free(w);
                }
                if (bv >= 0) { hit += bh; miss += bm; odd += bo; memcpy(u, bu, l->n); at += snprintf(line + at, at < 380 ? 400 - at : 0, " %d:%d", ch, bv); if (at > 380) at = 380; } free(bu);
            }
            int other = 0; for (int i = 0; i < l->n; i++) other += l->e[i].kind == L_NOTE && !u[i] && l->e[i].t >= b0 - 3 && l->e[i].t < b0 + len - 3;
            int score = hit - miss - other; if (score > bestscore) { bestscore = score; bestp = q; bmiss = miss; bodd = odd; memcpy(bused, u, l->n); strcpy(bline, line); } free(u);
        }
        double len = bestp < 0 ? room : fmin(s->pat[bestp].len, room); if (bestp >= 0) memcpy(used, bused, l->n); free(bused);
        fprintf(f, "  bar %5.1f: pattern %d of %d, %d notes we expected and DirectMusic left out, %d with other loudness or length; variations (channel:number)%s\n", b0 / s->bar + 1, bestp + 1, s->npat, bmiss, bodd, bline);
        r->order[r->blocks++] = bestp + 1; r->missing += bmiss; r->odd += bodd; b0 += len;
    }
    int shown = 0; for (int i = 0; i < l->n; i++) if (l->e[i].kind == L_NOTE && !used[i] && l->e[i].t < last - 200) { r->foreign++; if (shown++ < 10) fprintf(f, "  not in our reading: tick %d channel %d key %d velocity %d length %d (written %04x)\n", l->e[i].t, l->e[i].ch, l->e[i].key, l->e[i].vel, l->e[i].dur, l->e[i].value); }
    fprintf(f, "  %d notes by DirectMusic; %d of them not in our reading of the file; %d of ours it didn't play\n", r->notes, r->foreign, r->missing); free(used);
}

/* ---- sound */
#define FN 2048
#define HOP 1024
#define BANDS 24
static double win[FN]; static int bandof[FN / 2];
static void fft(double *re, double *im, int n)
{
    for (int i = 1, j = 0; i < n; i++) { int b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) { double t = re[i]; re[i] = re[j]; re[j] = t; t = im[i]; im[i] = im[j]; im[j] = t; } }
    for (int m = 2; m <= n; m <<= 1) { double a = -2 * M_PI / m, wr = cos(a), wi = sin(a); for (int i = 0; i < n; i += m) { double cr = 1, ci = 0; for (int k = 0; k < m / 2; k++) { double *x = re + i + k, *y = im + i + k, tr = x[m / 2] * cr - y[m / 2] * ci, ti = x[m / 2] * ci + y[m / 2] * cr; x[m / 2] = x[0] - tr; y[m / 2] = y[0] - ti; x[0] += tr; y[0] += ti; double q = cr * wr - ci * wi; ci = cr * wi + ci * wr; cr = q; } } }
}
static double lowof(int b) { return 40 * pow(16000 / 40.0, (double)b / BANDS); }
static float *bands(const int16_t *x, int frames, int *nt)
{
    if (!win[1]) { for (int i = 0; i < FN; i++) win[i] = 0.5 - 0.5 * cos(2 * M_PI * i / FN); for (int k = 0; k < FN / 2; k++) { double h = (double)k * CMP_RATE / FN; int b = -1; for (int i = 0; i < BANDS; i++) if (h >= lowof(i) && h < lowof(i + 1)) b = i; bandof[k] = b; } }
    int n = frames / HOP - 1; if (n < 0) n = 0; float *o = calloc((size_t)(n + 1) * BANDS, sizeof *o); static double re[FN], im[FN];
    for (int t = 0; t < n; t++) { for (int i = 0; i < FN; i++) { re[i] = x[2 * (t * HOP + i)] * win[i]; im[i] = x[2 * (t * HOP + i) + 1] * win[i]; } fft(re, im, FN);      /* left as real, right as imaginary: k and -k together hold both */
        for (int k = 1; k < FN / 2; k++) if (bandof[k] >= 0) o[t * BANDS + bandof[k]] += (float)((re[k] * re[k] + im[k] * im[k] + re[FN - k] * re[FN - k] + im[FN - k] * im[FN - k]) / FN); }
    *nt = n; return o;
}
static int dcmp(const void *a, const void *b) { double x = *(const double *)a, y = *(const double *)b; return x < y ? -1 : x > y; }
static double median(double *v, int n) { if (!n) return 0; qsort(v, n, sizeof *v, dcmp); return v[n / 2]; }
static double dB(double p) { return 10 * log10(p + 1e-3); }

static float *resample(const float *in, int n, int from, int to, int *out)
{
    if (from == to) { float *o = malloc(2 * sizeof(float) * (n + 1)); memcpy(o, in, 2 * sizeof(float) * n); *out = n; return o; }
    double r = (double)to / from, c = r < 1 ? r : 1; int m = (int)(n * r); float *o = calloc(2 * (size_t)(m + 1), sizeof *o); enum { W = 24 };
    for (int i = 0; i < m; i++) { double x = i / r; int k = (int)x; double a = 0, b = 0, s = 0;
        for (int j = k - W + 1; j <= k + W; j++) { double d = x - j, y = M_PI * d * c * 0.97, w = 0.5 + 0.5 * cos(M_PI * d / W), h = (fabs(y) < 1e-9 ? 1 : sin(y) / y) * w; s += h; if (j >= 0 && j < n) a += in[2 * j] * h, b += in[2 * j + 1] * h; }
        o[2 * i] = (float)(a / s); o[2 * i + 1] = (float)(b / s); }
    *out = m; return o;
}
/* where `ours` begins in the recording: first by the rise and fall of loudness, then by the waveform itself */
static int align(const float *rec, int nr, const int16_t *ours, int no, double *corr)
{
    enum { S = 220 }; int a = nr / S, b = no / S, best = 0; double top = -1e30; double *ea = calloc(a + 2, 8), *eb = calloc(b + 2, 8), *da = calloc(a + 2, 8), *db = calloc(b + 2, 8);
    for (int i = 0; i < a; i++) { for (int j = 0; j < S; j++) ea[i] += fabs(rec[2 * (i * S + j)]) + fabs(rec[2 * (i * S + j) + 1]); ea[i] = log(ea[i] / S + 1e-4); }
    for (int i = 0; i < b; i++) { for (int j = 0; j < S; j++) eb[i] += abs(ours[2 * (i * S + j)]) + abs(ours[2 * (i * S + j) + 1]); eb[i] = log(eb[i] / S / 32768 + 1e-4); }
    for (int i = 1; i < a; i++) da[i] = fmax(0, ea[i] - ea[i - 1]); for (int i = 1; i < b; i++) db[i] = fmax(0, eb[i] - eb[i - 1]); eb[0] = 0;
    for (int l = -100; l < 800; l++) { double s = 0; for (int i = 1; i < b; i++) if (i + l > 0 && i + l < a) s += da[i + l] * db[i]; if (s > top) top = s, best = l; }
    /* then the waveform, in five places, allowing for 90 ms either way: slow pads mislead the first step */
    int at = best * S, fine = at; double bc = -2; enum { R = 4000 };
    for (int l = at - R; l <= at + R; l++) { double c = 0; for (int q = 0; q < 5; q++) { int from = (int)((0.35 + 0.12 * q) * no); double xy = 0, xx = 0, yy = 0; for (int i = from; i < from + CMP_RATE * 3 / 2 && i < no; i += 7) { int k = i + l; if (k < 0 || k >= nr) continue; double x = rec[2 * k] + rec[2 * k + 1], y = ours[2 * i] + ours[2 * i + 1]; xy += x * y; xx += x * x; yy += y * y; } c += xy / sqrt(xx * yy + 1e-9) / 5; } if (c > bc) bc = c, fine = l; }
    free(ea); free(eb); free(da); free(db); *corr = bc; return bc > 0.1 ? fine : at;
}
/* DirectMusic's clock runs up to 25 ms ahead or behind in its first seconds, and wanders by a few ms after: the lag of each half second, followed from the middle outwards */
static void follow(const float *rec, int nr, const int16_t *ours, int no, int lag, double *lags, int n)
{
    enum { H = CMP_RATE / 2, R = 180 };
    for (int dir = -1; dir <= 1; dir += 2) { double cur = lag; for (int w = n / 2; w >= 0 && w < n; w += dir) { double bc = -1; int bl = (int)cur; for (int l = (int)cur - R; l <= (int)cur + R; l++) { double xy = 0, xx = 0, yy = 0; for (int i = w * H - H / 2; i < w * H + H * 3 / 2; i += 3) { int k = i + l; if (i < 0 || i >= no || k < 0 || k >= nr) continue; double x = rec[2 * k] + rec[2 * k + 1], y = ours[2 * i] + ours[2 * i + 1]; xy += x * y; xx += x * x; yy += y * y; } double c = xy / sqrt(xx * yy + 1e-9) - fabs(l - cur) * 0.0004; if (c > bc) bc = c, bl = l; } if (bc > 0.35) cur += (bl - cur) * 0.7; lags[w] = cur; } }
}

void compare(MStyle *s, const Log *l, const float *rec, int nrec, int rate, double seconds, int16_t *ours, int16_t *al, int frames, Result *r, FILE *f)
{
    int n; float *x = resample(rec, nrec, rate, CMP_RATE, &n); replay(s, l, -1, seconds * CMP_RATE, 0, ours, frames);
    int16_t *dry = malloc(4 * (size_t)frames); replay(s, l, -1, seconds * CMP_RATE, 1, dry, frames);
    double c0; int lag = align(x, n, dry, frames, &c0), nl = 2 * frames / CMP_RATE + 1; double *lags = malloc((nl + 2) * sizeof *lags); follow(x, n, dry, (int)(seconds * CMP_RATE), lag, lags, nl); lags[nl] = lags[nl - 1]; memset(al, 0, 4 * (size_t)frames); int clipped = 0;
    for (int i = 0; i < 2 * frames; i++) { double h = i / 2 * 2.0 / CMP_RATE - 0.5; int w = h < 0 ? 0 : (int)h; if (w >= nl) w = nl - 1; double pos = i / 2 + lags[w] + (h > w ? h - w : 0) * (lags[w + 1] - lags[w]); int k = (int)floor(pos); double fx = pos - k; k = 2 * k + (i & 1); if (k >= 0 && k + 2 < 2 * n) { double v = (x[k] * (1 - fx) + x[k + 2] * fx) * 32768; if (v > 32767) v = 32767, clipped++; if (v < -32768) v = -32768, clipped++; al[i] = (int16_t)lrint(v); } }
    free(x); r->lag = lag / (double)CMP_RATE; int nt; float *A = bands(al, frames, &nt), *B = bands(ours, frames, &nt), *C[MCHANS] = { 0 };
    int body = (int)(seconds * CMP_RATE / HOP); if (body > nt) body = nt; double *v = malloc((nt * BANDS + 8) * sizeof *v); int m = 0;
    fprintf(f, "\nSOUND\n  the recording starts %.3f s before the music; %d samples at the limit; DirectMusic's clock against ours, ms:", r->lag, clipped); for (int w = 0; w < nl; w += 4) fprintf(f, " %+.1f", (lags[w] - lag) * 1000 / CMP_RATE); fprintf(f, "\n"); free(lags);
#define TOT(P, t) ({ double q = 0; for (int b = 0; b < BANDS; b++) q += (P)[(t) * BANDS + b]; q; })
    double loud = 0; for (int t = 0; t < body; t++) loud = fmax(loud, TOT(B, t));
    for (int t = 0; t < body; t++) if (TOT(B, t) > loud * 1e-4) v[m++] = dB(TOT(B, t)) - dB(TOT(A, t));
    r->gain = median(v, m); if (loud < 1) { fprintf(f, "  ours is silent\n"); r->gain = 0; } double g = pow(10, r->gain / 10); fprintf(f, "  overall: ours is %+.1f dB against DirectMusic\n", r->gain);
    double la = 0, ra = 0, lb = 0, rb = 0; for (int i = 0; i < frames; i++) { la += (double)al[2 * i] * al[2 * i]; ra += (double)al[2 * i + 1] * al[2 * i + 1]; lb += (double)ours[2 * i] * ours[2 * i]; rb += (double)ours[2 * i + 1] * ours[2 * i + 1]; }
    r->bal = dB(lb) - dB(rb) - dB(la) + dB(ra); fprintf(f, "  left against right: ours leans %+.1f dB further left\n", r->bal);
    fprintf(f, "  by pitch range, once the overall difference is taken out (ours louder = +):\n");
    for (int b = 0; b < BANDS; b++) { m = 0; for (int t = 0; t < body; t++) { double a = A[t * BANDS + b] * g, o = B[t * BANDS + b], tt = TOT(B, t); if (tt > loud * 1e-4 && (o > tt * 1e-3 || a > tt * 1e-3)) v[m++] = dB(o) - dB(a); } if (m > 5) fprintf(f, "    %6.0f - %6.0f Hz %+5.1f dB  (%d%% of the time)\n", lowof(b), lowof(b + 1), median(v, m), 100 * m / (body ? body : 1)); }
    double *d = calloc(nt + 1, sizeof *d); int good = 0, all = 0; m = 0;
    for (int t = 0; t < body; t++) { double ta = TOT(A, t) * g, tb = TOT(B, t), top = fmax(ta, tb), q = 0, w = 0; d[t] = -1; if (top < loud * 1e-4 || top <= 0) continue;
        for (int b = 0; b < BANDS; b++) { double a = A[t * BANDS + b] * g + top * 1e-4, o = B[t * BANDS + b] + top * 1e-4, k = sqrt(fmax(a, o) / top); q += k * fabs(dB(a) - dB(o)); w += k; } d[t] = w > 0 ? q / w : 0; v[m++] = d[t]; all++; good += d[t] < 3; }
    r->dist = median(v, m); r->match = all ? 100.0 * good / all : 0; fprintf(f, "  typical difference in tone: %.1f dB; %.0f%% of the time under 3 dB\n", r->dist, r->match);
    m = 0; for (int w = 0; w + CMP_RATE <= seconds * CMP_RATE && w + CMP_RATE < frames; w += CMP_RATE) { if (TOT(B, w / HOP + CMP_RATE / HOP / 2 < nt ? w / HOP + CMP_RATE / HOP / 2 : nt - 1) < loud * 1e-3) continue; double bc = -1; for (int k = -90; k <= 90; k++) { double xy = 0, xx = 0, yy = 0; for (int i = 200; i < CMP_RATE - 200; i += 2) { double p = al[2 * (w + i + k > 0 ? w + i + k : 0)], q = dry[2 * (w + i)]; xy += p * q; xx += p * p; yy += q * q; } double c = xy / sqrt(xx * yy + 1e-9); if (c > bc) bc = c; } v[m++] = bc; }
    r->corr = median(v, m); fprintf(f, "  waveforms alike, our reverb left out (1 = the same): %.3f\n", r->corr);
    /* each channel on its own: which loudness would make ours add up to the recording? */
    int chs[MCHANS], nc = 0; int16_t *solo = malloc(4 * (size_t)frames), *W[MCHANS];
    for (int c = 0; c < MCHANS; c++) { int k = 0; for (int i = 0; i < l->n; i++) k += l->e[i].kind == L_NOTE && l->e[i].ch == c; if (!k) continue; if (!s->ch[c].inst) { fprintf(f, "  channel %2d: %d notes, no instrument: silent in ours\n", c, k); continue; } replay(s, l, c, seconds * CMP_RATE, 1, solo, frames); C[c] = bands(solo, frames, &nt); W[nc] = solo; solo = malloc(4 * (size_t)frames); chs[nc++] = c; }
    free(solo);
    /* least squares on the waveforms: exact when both play in step */
    double M[MCHANS][MCHANS + 1]; int len = (int)(seconds * CMP_RATE); if (len > frames) len = frames;
    for (int a = 0; a < nc; a++) { for (int b = 0; b <= nc; b++) { const int16_t *p = W[a], *q = b < nc ? W[b] : al; double z = 0; for (int i = 0; i < 2 * len; i++) z += (double)p[i] * q[i]; M[a][b] = z; } M[a][a] *= 1.0001; M[a][a] += 1; }
    for (int a = 0; a < nc; a++) for (int b = 0; b < nc; b++) if (b != a) { double k = M[b][a] / M[a][a]; for (int c = a; c <= nc; c++) M[b][c] -= k * M[a][c]; }
 
    fprintf(f, "  each channel, once the overall difference is taken out (ours louder = +; only as good as the waveforms are alike):\n");
    for (int c = 0; c < nc; c++) { double e = 0; int k = chs[c], notes = 0; for (int i = 0; i < body * BANDS; i++) e += C[k][i]; double sum = 0; for (int i = 0; i < body * BANDS; i++) sum += B[i]; for (int i = 0; i < l->n; i++) notes += l->e[i].kind == L_NOTE && l->e[i].ch == k; fprintf(f, "    channel %2d, instrument %06x, %4d notes, %4.1f%% of the sound: %+6.1f dB\n", k, s->ch[k].patch, notes, 100 * e / (sum + 1e-9), M[c][nc] / M[c][c] < 1e-3 ? 60.0 : -20 * log10(M[c][nc] / M[c][c]) - r->gain); free(W[c]); }
    /* the worst seconds */
    fprintf(f, "  where they differ most:\n"); int per = CMP_RATE / HOP;
    for (int k = 0; k < 5; k++) { int bt = -1; double bd = 0; for (int t = 0; t + per <= body; t += per) { double q = 0; int c = 0; for (int i = t; i < t + per; i++) if (d[i] >= 0) q += d[i], c++; if (c > per / 2 && q / c > bd) bd = q / c, bt = t; } if (bt < 0) break;
        double ea = 0, eb = 0; for (int i = bt; i < bt + per; i++) { ea += TOT(A, i) * g; eb += TOT(B, i); d[i] = -1; } double t0 = bt * (double)HOP / CMP_RATE, tk = s->tempo / 60 * MTICKS; int on[MCHANS] = { 0 }; for (int i = 0; i < l->n; i++) if (l->e[i].kind == L_NOTE && l->e[i].t / tk < t0 + 1 && (l->e[i].t + l->e[i].dur) / tk > t0) on[l->e[i].ch & 31]++;
        fprintf(f, "    %5.1f s: %.1f dB apart, loudness %+.1f dB; channels", t0, bd, dB(eb) - dB(ea)); for (int c = 0; c < MCHANS; c++) if (on[c]) fprintf(f, " %d", c); fprintf(f, "\n"); }
    fprintf(f, "  dying away after the stop, dB below the music, each 0.1 s:\n");
    for (int q = 0; q < 2; q++) { const int16_t *w = q ? ours : al; double full = 0; for (int i = 0; i < seconds * CMP_RATE && i < frames; i++) full += (double)w[2 * i] * w[2 * i] + (double)w[2 * i + 1] * w[2 * i + 1]; full /= seconds * CMP_RATE; fprintf(f, "    %s", q ? "ours       " : "DirectMusic"); for (int k = 0; k < 15; k++) { double e = 0; int a = (int)((seconds + k * 0.1) * CMP_RATE); for (int i = a; i < a + CMP_RATE / 10 && i < frames; i++) e += (double)w[2 * i] * w[2 * i] + (double)w[2 * i + 1] * w[2 * i + 1]; fprintf(f, " %.0f", dB(e / (CMP_RATE / 10)) - dB(full)); } fprintf(f, "\n"); }
    free(dry); for (int c = 0; c < MCHANS; c++) free(C[c]); free(A); free(B); free(v); free(d);
}

#ifdef SELFTEST
/* the notes our own player picks, as a log */
void selftest_log(MStyle *s, const MTemplate *t, double sec, Log *l)
{
    MPlayer *p = mp_new(CMP_RATE, 99); double end = sec * s->tempo / 60 * MTICKS, base = 0; __sync_add_and_fetch(&s->refs, 1); p->now.s = s; p->now.t = *t;
    while (base + p->pos < end) { if (p->pos >= t->len - 0.01) { base += t->len; p->pos = 0; } groove_at(p); pattern(p); double lim = fmin(p->pat1, nextcmd(p));
        for (int i = 0; i < p->nev; i++) { Ev *e = &p->ev[i]; double q = p->pat0 + e->m / tick(p); if (q >= lim || base + q >= end) continue; if (e->kind == E_NOTE) log_add(l, (LogEv){ .kind = L_NOTE, .ch = e->ch, .t = (int32_t)lrint(base + q), .dur = (int32_t)lrint(e->dur / tick(p)), .key = e->key - s->ch[e->ch].tr, .vel = e->vel }); if (e->kind == E_VOL) log_add(l, (LogEv){ .kind = L_CONTROL, .ch = e->ch, .t = (int32_t)lrint(base + q), .a = 0xB0, .b = 7, .c = (int)e->v }); if (e->kind == E_BEND) log_add(l, (LogEv){ .kind = L_CONTROL, .ch = e->ch, .t = (int32_t)lrint(base + q), .a = 0xE0, .b = (int)e->v & 127, .c = (int)e->v >> 7 }); }
        p->nev = 0;
        p->pos = lim; }
    mp_free(p);
}
#endif
