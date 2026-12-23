/* Two players, one list of notes: what DirectMusic played (caught as it played it) and how it sounded, against our own player given the same notes. */
#ifndef ANALYSE_H
#define ANALYSE_H
#include "../../modules/music/musicfile.h"
#include <stdio.h>
enum { L_NOTE, L_CURVE, L_CONTROL, L_PATCH, L_TEMPO, L_OTHER };
typedef struct { int kind, ch; int32_t t, dur; int key, vel, value, a, b, c, shape, flags, type; double tempo; } LogEv;      /* t in ticks from the piece's start */
typedef struct { int n, cap; LogEv *e; } Log;
void log_add(Log *l, LogEv e);
#define CMP_RATE 44100
typedef struct { double match, gain, dist, corr, lag, bal; int blocks, foreign, missing, odd, order[64], notes; } Result;
/* our player performs the log; solo -1 = everything; all cut at frame `stop`; dry: without reverb. 16-bit stereo, 44100, `frames` long, starts at the piece's first tick */
void replay(MStyle *s, const Log *l, int solo, double stop, int dry, int16_t *out, int frames);
/* are DirectMusic's notes the ones we read in the file, and which patterns did it take? */
void check_notes(const MStyle *s, const MTemplate *t, const Log *l, double seconds, Result *r, FILE *f);
/* rec: DirectMusic's recording at `rate`, begun at most 3 s before the piece. aligned: 2 * frames samples for the recording, cut to our start */
void compare(MStyle *s, const Log *l, const float *rec, int nrec, int rate, double seconds, int16_t *ours, int16_t *aligned, int frames, Result *r, FILE *f);
#endif
