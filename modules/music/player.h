/* Plays the game's music: picks patterns and variations as DirectMusic does, and turns notes into sound with the style's sample bank.
 * One piece at a time; the next one takes over at the next bar, beat or at once. No locking in here: the caller keeps
 * mp_render and the other calls apart. */
#ifndef PLAYER_H
#define PLAYER_H
#include "musicfile.h"
enum { MP_NOW, MP_BEAT, MP_BAR };
typedef struct MPlayer MPlayer;
MPlayer *mp_new(int rate, uint32_t seed);
void mp_free(MPlayer *p);
void mp_play(MPlayer *p, MStyle *s, const MTemplate *t, int repeats, int32_t start, int when);     /* takes a reference of its own */
void mp_stop(MPlayer *p, int when);
int mp_playing(const MPlayer *p, const MStyle *s);       /* s NULL: anything; else also when it is only waiting for its bar */
int32_t mp_position(const MPlayer *p);                   /* ticks into the piece, -1 = nothing on */
void mp_volume(MPlayer *p, int hundredths_db);
void mp_groove(MPlayer *p, int offset);
void mp_dry(MPlayer *p);                                /* no reverb: for tests */
void mp_render(MPlayer *p, int16_t *out, int frames);    /* stereo */
typedef struct { long patterns, notes, played, noinst, nokey, nosample, peakvoices; int peak; long clipped; } MStats;
const MStats *mp_stats(const MPlayer *p);
#endif
