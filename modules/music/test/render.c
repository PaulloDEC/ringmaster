/* Offline: render.exe <Music folder> [-w out.wav song style-number seconds [seed]]. Without -w: every style in every song, checks and a table. */
#include "../player.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <strings.h>
#include <time.h>
static uint8_t *slurp(const char *dir, const char *name, long *n)
{
    char f[1200]; DIR *d = opendir(dir); struct dirent *e; uint8_t *b = NULL; if (!d) return NULL;
    while ((e = readdir(d))) if (!strcasecmp(e->d_name, name)) { snprintf(f, sizeof f, "%s/%s", dir, e->d_name); FILE *h = fopen(f, "rb"); if (!h) break; fseek(h, 0, SEEK_END); *n = ftell(h); rewind(h); b = malloc(*n + 1); if (fread(b, 1, *n, h) != (size_t)*n) exit(2); fclose(h); break; }
    closedir(d); return b;
}
static MStyle *load(const char *dir, const char *name)
{
    long n; uint8_t *b = slurp(dir, name, &n); if (!b) return NULL; MStyle *s = mstyle_parse(b, n); free(b); if (!s) return NULL;
    for (int c = 0; c < MCHANS; c++) if (s->ch[c].file[0]) {
        for (int k = 0; k < c; k++) if (s->ch[k].bank && !strcasecmp(s->ch[k].file, s->ch[c].file)) { s->ch[c].bank = s->ch[k].bank; s->ch[k].bank->refs++; break; }
        if (!s->ch[c].bank && (b = slurp(dir, s->ch[c].file, &n))) s->ch[c].bank = mbank_parse(b, n);
        s->ch[c].inst = mbank_find(s->ch[c].bank, s->ch[c].patch);
    }
    return s;
}
static int tpl(const char *dir, MTemplate *t) { DIR *d = opendir(dir); struct dirent *e; int ok = 0; while (d && (e = readdir(d))) if (strcasestr(e->d_name, ".tpl")) { long n; uint8_t *b = slurp(dir, e->d_name, &n); ok = b && mtemplate_parse(b, n, t); free(b); } if (d) closedir(d); return ok; }
static void wav(const char *f, const int16_t *s, int n) { FILE *o = fopen(f, "wb"); uint32_t h[11] = { 0x46464952, 36 + n * 4, 0x45564157, 0x20746d66, 16, 0x00020001, 44100, 176400, 0x00100004, 0x61746164, n * 4 }; fwrite(h, 4, 11, o); fwrite(s, 4, n, o); fclose(o); }
int main(int argc, char **argv)
{
    if (argc < 2) return 1;
    int bad = 0; char dir[1000];
    if (argc > 6 && !strcmp(argv[2], "-w")) {
        MTemplate t; snprintf(dir, sizeof dir, "%s/%s", argv[1], argv[4]); MStyle *s = load(dir, argv[5]); if (!s || !tpl(dir, &t)) return 1;
        int n = atoi(argv[6]) * 44100; int16_t *o = malloc(n * 4); MPlayer *p = mp_new(44100, argc > 7 ? atoi(argv[7]) : 1); mp_play(p, s, &t, 999, 0, MP_BAR); for (int i = 0; i < n; i += 441) mp_render(p, o + 2 * i, 441); wav(argv[3], o, n);
        printf("peak %d, clipped %ld\n", mp_stats(p)->peak, mp_stats(p)->clipped); mp_free(p); mstyle_free(s); free(o); return 0;
    }
    DIR *top = opendir(argv[1]); struct dirent *e; long styles = 0, tot = 0, lost = 0, noi = 0; double cpu = 0, secs = 0;
    while (top && (e = readdir(top))) { if (e->d_name[0] == '.' || strchr(e->d_name, '.')) continue; snprintf(dir, sizeof dir, "%s/%s", argv[1], e->d_name); MTemplate t; if (!tpl(dir, &t)) { printf("FAIL no template in %s\n", dir); bad++; continue; }
        DIR *d = opendir(dir); struct dirent *f; while ((f = readdir(d))) if (strcasestr(f->d_name, ".sty")) {
            MStyle *s = load(dir, f->d_name); styles++; if (!s) { printf("FAIL %s\n", f->d_name); bad++; continue; }
            static int16_t o[2 * 441]; MPlayer *p = mp_new(44100, 7); mp_play(p, s, &t, 0, 0, MP_BAR); clock_t c0 = clock(); int i = 0; long quiet = 0, run = 0; for (; i < 60000 && mp_playing(p, NULL); i++) { mp_render(p, o, 441); int m = 0; for (int k = 0; k < 882; k++) if (abs(o[k]) > m) m = abs(o[k]); if (m < 20) { if (++run > quiet) quiet = run; } else run = 0; }
            cpu += (double)(clock() - c0) / CLOCKS_PER_SEC; secs += i / 100.0; double want = t.len / (double)MTICKS * 60 / s->tempo; const MStats *q = mp_stats(p);
            printf("%-22s %6.1f s, %3ld patterns, %5ld notes, %4ld lost (%ld no bank, %ld no key), %2ld voices, peak %5d, longest silence %.1f s\n", f->d_name, i / 100.0, q->patterns, q->notes, q->notes - q->played, q->noinst, q->nokey, q->peakvoices, q->peak, quiet / 100.0);
            if (i / 100.0 < want - 0.1 || i / 100.0 > want + 0.1) { printf("FAIL length: wanted %.1f\n", want); bad++; } if (q->clipped) { printf("FAIL clipped %ld\n", q->clipped); bad++; } if (q->notes - q->played > q->noinst + q->nokey) { printf("FAIL notes lost\n"); bad++; }
            tot += q->notes; lost += q->notes - q->played; noi += q->noinst; mp_free(p); if (s->refs != 1) { printf("FAIL references %ld\n", s->refs); bad++; } mstyle_free(s); }
        closedir(d); }
    if (top) closedir(top);
    printf("%ld styles, %ld notes, %ld lost (%ld on channels without an instrument); %.0f times faster than real time; %d failed\n", styles, tot, lost, noi, secs / cpu, bad); return bad != 0;
}
