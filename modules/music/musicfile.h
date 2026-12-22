/* The game's music files: sample banks (.dls, DLS level 1) and styles (.sty, DirectMusic). Read once, then never changed, so the
 * player's thread can use them without a lock. Counted references. What the files hold: docs/music-plan.md. */
#ifndef MUSICFILE_H
#define MUSICFILE_H
#include <stdint.h>

typedef struct { const int16_t *s; int16_t *own; int n, rate; int unity, fine, atten, loop, ls, ll; } MWave;
/* envelopes: times in seconds for the full range, sustain 0..1; eg2 moves the pitch by up to `bend` cents */
typedef struct { double attack, decay, sustain, release; } MEnv;
typedef struct { MEnv eg1, eg2; double bend, pan; } MArt;
typedef struct { int k0, k1, group, overlap, wave, unity, fine, atten, loop, ls, ll; MArt a; } MRegion;
typedef struct { uint32_t patch; int nr; MRegion *r; } MInst;
typedef struct { volatile long refs; uint8_t *data; int nw, ni; MWave *w; MInst *i; } MBank;

typedef struct { int32_t t, dur; uint32_t vars; uint16_t value; uint8_t vel, velrange, timerange, durrange, mode; } MNote;
typedef struct { int32_t t, dur, reset; uint32_t vars; int16_t from, to, rest; uint8_t type, shape, cc, flags; } MCurve;
typedef struct { uint8_t id[16]; int32_t len; uint32_t valid; int nn, nc; MNote *n; MCurve *c; } MPart;
typedef struct { int32_t len; int g0, g1, bars, np; struct { int part, ch; } p[64]; } MPattern;
typedef struct { int used; uint32_t patch, flags; int pan, vol, tr; char file[64]; MBank *bank; MInst *inst; } MChan;
#define MCHANS 32
typedef struct { volatile long refs; double tempo; int bar; int np, npat; MPart *part; MPattern *pat; MChan ch[MCHANS]; char name[40]; } MStyle;
typedef struct { int32_t len; int ncmd; struct { int32_t t; int groove; } cmd[32]; } MTemplate;

enum { MB_VOL = 0x40, MB_PAN = 0x20, MB_TRANS = 0x80, MB_PATCH = 1 };
#define MTICKS 768                                      /* to a quarter note */

MBank *mbank_parse(uint8_t *data, long n);              /* takes `data` (malloc) over, also when it fails */
MInst *mbank_find(MBank *b, uint32_t patch);
void mbank_free(MBank *b);
MStyle *mstyle_parse(const uint8_t *data, long n);      /* channels have no banks yet: look for ch[].file */
void mstyle_free(MStyle *s);
int mtemplate_parse(const uint8_t *data, long n, MTemplate *t);
/* DirectMusic writes notes as octave, step in the chord, step in the scale, accidental; the game's only chord is C major 7 */
int mnote_key(int value, int mode);
#endif
