/* Does the comparison find what is there? Our own player stands in for DirectMusic, with differences put in on purpose. selftest <Music folder> */
#define main render_main
#include "../../modules/music/test/render.c"
#undef main
#include "analyse.h"
#include <math.h>
extern void selftest_log(MStyle *, const MTemplate *, double, Log *);
int main(int argc, char **argv)
{
    if (argc < 2) return 1; int bad = 0; static const char *const list[][2] = { { "song1", "song1-2.sty" }, { "song2", "song2-3.sty" }, { "boss2", "boss2-1.sty" }, { "menu", "menus1.sty" }, { "song6", "song6-9.sty" } };
    for (int k = 0; k < 5; k++) {
        char d[600]; snprintf(d, sizeof d, "%s/%s", argv[1], list[k][0]); MTemplate t; MStyle *s = load(d, list[k][1]); if (!s || !tpl(d, &t)) return 1;
        double sec = 24; Log l = { 0 }; selftest_log(s, &t, sec, &l); int fr = (int)((sec + 2) * CMP_RATE); int16_t *a = calloc(fr, 4), *b = calloc(fr, 4), *c = calloc(fr, 4), *one = calloc(fr, 4); Result r = { 0 };
        int big = 0; int cnt[MCHANS] = { 0 }; for (int i = 0; i < l.n; i++) if (l.e[i].kind == L_NOTE && s->ch[l.e[i].ch].inst) cnt[l.e[i].ch]++; for (int i = 0; i < MCHANS; i++) if (cnt[i] > cnt[big]) big = i;
        replay(s, &l, -1, sec * CMP_RATE, 0, a, fr); replay(s, &l, big, sec * CMP_RATE, 0, one, fr); int nr = (int)((sec + 3) * 48000); float *rec = calloc(nr, 8);
        for (int i = 0; i < nr; i++) { double x = i * 44100.0 / 48000 - 0.35 * 44100; int q = (int)floor(x); double fx = x - q; if (q < 0 || q + 1 >= fr) continue; for (int e = 0; e < 2; e++) { double v = (a[2 * q + e] + 0.6 * one[2 * q + e]) * (1 - fx) + (a[2 * q + 2 + e] + 0.6 * one[2 * q + 2 + e]) * fx; rec[2 * i + e] = (float)(v / 32768 * 0.5 + ((rand() & 255) - 128) * 1e-7); } }      /* 6 dB down, one channel 4 dB up, 0.35 s late */
        printf("==== %s: channel %d is 4 dB louder in the recording, all of it 6 dB down, 0.350 s late\n", list[k][1], big); check_notes(s, &t, &l, sec, &r, stdout); compare(s, &l, rec, nr, 48000, sec, b, c, fr, &r, stdout);
        printf("---- match %.0f, gain %+.1f, lag %.3f, foreign %d, missing %d, odd %d\n\n", r.match, r.gain, r.lag, r.foreign, r.missing, r.odd); if (r.foreign || r.missing || r.odd || fabs(r.lag - 0.35) > 0.002 || r.gain < 1.5 || r.gain > 6.5) { bad++; printf("FAIL\n"); }
        free(a); free(b); free(c); free(one); free(rec); free(l.e); mstyle_free(s);
    }
    printf("%d failed\n", bad); return bad;
}
