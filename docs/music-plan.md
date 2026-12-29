# Ringmaster's music player (researched and built 23 Dec 2026)

Question (PaulloDEC): how hard would our own music player be, the way we replaced the renderer? Answer: much smaller. Built the same day, `modules/music`, proxy v25, corrected in v26.

## Where the music code is
There is no music module to replace. `cshell.dll` talks to Windows' DirectMusic directly (class at `0x201c8e00`, about 60 short functions,
`0x200ce1b0`-`0x200d0a00`, and a playlist above it, `0x200d8660`-`0x200d9fc0`). All of it is already decompiled. The playing itself is Microsoft's:
loader, styles, composer, performance, software synthesiser. That is what Wine lacks and what we would write, from the documented file formats; no need
to decompile Microsoft's code.

## What the game asks for
Load and unload a song folder; set the intensity (1 and up = which style file); start (at once, next beat or next bar: `+0x47c` = 0x4000 / 0x1000 / 0x2000);
stop; volume; pause and resume; groove level (from one place). Compiled in but never called: transitions, motifs, segments built from a shape, separate bands.

## What the files use (93 files, 15 songs, 56 MB)
| | |
|---|---|
| Styles | 46, with 161 patterns, 723 parts, 58,302 notes, 96,687 controller steps |
| Patterns | mostly 16 bars, all 4/4. No fills, intros, breaks or endings. One groove level is ever asked for |
| Chords | one chord map, the same file 15 times, one chord type (C major 7). So no real composing: DirectMusic picks among finished patterns |
| Chance | which pattern comes next; which of up to 32 variations a part plays; small changes of velocity (12% of notes) and timing (1%) |
| Controllers | pitch bend, volume, modulation, channel pressure. 99.9% are single steps, not ramps |
| Sample banks | 16, DLS level 1: 122 instruments, 744 samples, nearly all 16-bit mono at up to 22 kHz, 3 in ADPCM |

## The test (first test, since replaced by `modules/music/test/render.c`)
A player of 164 lines, written from scratch, reads the game's files and writes a WAV. Eight pieces tried: all played, 4 notes in about 6,700 outside every
key range, 28 voices at most, over 100 times faster than real time. Not judged yet against the original by ear.
Over all files 99.4% of the chord notes land in a key range with the chord's root at 0. Other roots score nearly as well, so the root is NOT proven by this.

## What is still open
1. **Faithfulness.** No recording of the original here. Needed: the synthesiser's curves (volume, envelopes), the root, the order in which patterns and
   variations are picked (never the same twice?), what is cut at a change of intensity. Reference: a loopback recording from PaulloDEC's Windows PC, or a debug build
   that logs the notes DirectMusic plays.
2. **boss1** uses five General MIDI instruments from Windows' own bank (`gm.dls`, Roland; can't be shipped). On Windows the file is there; on the Deck a free
   replacement or leaving them out. `song5-8` asks for three instruments its bank doesn't have (82 notes).
3. Several banks share one id (5 ids for 16 files), so they must be foun## How it is built (`modules/music`)
- `musicfile.c` reads banks, styles and templates. `player.c` picks patterns and variations and makes the sound (own synthesiser, 44.1 kHz). Both plain C, no Windows.
- `dmusic.c` takes DirectMusic's place: the game's import of `CoCreateInstance` is pointed at us, and for the performance, loader and composer it gets our objects,
  with the same function tables. No byte of the game's code is changed, its playlist, saves and scripts go on as before. (The first plan was to replace
  the game's own small functions; this needs fewer assumptions.) Sound goes out by waveOut on a thread of its own; the device is open only while music plays.
- `[Sound] MusicPlayer`: 0 ours (the default everywhere since proxy v28), 2 DirectMusic; 1 = 0 (until v27: 0 automatic, 1 ours). Launcher: Sound tab, "Music player".
- `gm/brass.dls`: boss 1's missing instruments, cut from FluidR3 GM (MIT) by `tools/make_gm_bank.py`; Windows' `gm.dls` is used instead where there is one.
- Found while building: of a part's 32 variations only the ones with a chord flag set are in use (bits below 28; `0x20000000` alone = switched off). The banks connect
  nothing to the LFO: no vibrato. Notes without a sample are drum hits the authors gave none, not ours to fix.

Tests: `make test` in modules/dinput (made-up style: switches, stops, pauses to the sample, damaged files). `test/render.c` with the real Music folder: 46 styles, all
of the right length, none clipped, about 160 times faster than real time. `test/drive_game.c`: in the real game under Wine, loads song 2 and boss 1 and steps through intensity,
volume, pause and stop by the game's own functions. In about 45 starts of the game two
froze before the menu: one log goes silent after 9 s, the other start sat for over 140 s (movies nobody skips take 94 s, then the menu comes). Both were slow first starts after a pause, both
with proxy v25 opening the sound device at start-up. Cause not found; no thread state was caught. The device was meant to open only with the first piece, but until build 70 it still opened for
3 s at start-up; put right in build 71. 18 starts with Escape pressed from the first moment (9 without the player, 9 with): no freeze.

## Measured against DirectMusic (23 Dec, PaulloDEC's Windows PC, `tools/music_compare`: menus1 and song1-2)
- **Notes**: all 489 that DirectMusic played are in our reading of the files, none missing, loudness and length included. So chord root 0, variations, patterns: proven.
- **Loudness**: a full-scale sample at full volume is 1.0, not the 0.5 first assumed. Volume, velocity and the attack hold on the instruments heard.
- **Pitch**: the synthesizer works in whole cents and 1/4096ths, always rounded down (`ratio`), up to 1.5 cents flat away from a sample's own key. Copied: without it layered pads drift apart
  differently (waveform match of song1-2 0.48 before, 0.90 after).
- **Reverb**: on by default, 60 dB in 1.0 s at every pitch, 12 to 14 dB below the music when the notes stop. Ours is a reverb of our own with those figures, not the same echoes.
- **Stopping and switching** cut every sounding note within about 10 ms; only the reverb stays. A note's own release is not played.
- **Notes from before the bar line** (up to 84 ticks, 8 styles) do sound early. Ours plays everything 0.1 s after its place to allow for it.
- DirectMusic's clock is up to 25 ms off in the first seconds after it starts, and wanders by 1 to 2 ms: not copied.
- Peaks: at full volume ten styles go over the top. DirectMusic cuts them off; ours has a limiter that works only then.
- After: menus1 -1.0 dB overall, song1-2 +0.7 dB (mono copies).

### All 46 pieces (23 Dec, second run)
- **Notes: every one right in all 46**, none missing. 16 pieces are clean recordings; someone was talking on the PC during most of the rest, which were judged in the pauses.
- Clean pieces: ours 0.1 to 1.5 dB too quiet, 0.76 on average (stereo), corrected (proxy v27: DRY 0.95, WET 0.305). Balance across pitch within 1 dB from 40 Hz to 5 kHz; ours a little brighter above 7 kHz. The end of the reverb agrees.
- boss1-4 played alone is silent in DirectMusic too.
- Credits music (tallyscreen-1): the folder has two banks, `tallydls.dls` (a left-over with other instrument numbers) and `tallyscreendls.dls`, the one the style names. The game keeps the last `.dls` of a file list
  that is built back to front (client 01cd3420, cshell 200d9050), so the left-over, and DirectMusic plays nothing. Ours goes by the style and plays it. Kept: it is what was meant.
- Good enough: PaulloDEC doesn't want exactness beyond this. Not settled: whether a pattern may come twice in a row (only two changes were recorded, both to another pattern).

## Does it behave like the original? (read in the code and the levels, 23 Dec)
Which piece plays, when it changes and how loud it is are decided by the game's code and the levels' scripts; both players only carry it out.
- **Jukeboxes** (R1M1A, R2M1A, R4M1A): the script `musicfader` asks for intensity 9 after 2 s, 0 after 20 s and the level's own after 70 s. Songs 1, 5 and 6 have a "-9" style
  for this: a written-out fade. Ours, measured: silent after 11 to 14 s, before the 20 s stop. The game's own fade message (`MID_MUSIC_FADEOUT`) does nothing: its handler `0x200d9d60` is empty.
- **Menu during a level** (cshell `0x2002bff0`, `0x2002c090`), and the focus change (`0x200c80b2`): stop, and later play again from a starting point. The game stores the performance's clock, not the place in
  the piece, so the original takes up at an unrelated point or at the beginning. Ours goes on where it was. The one difference made on purpose.

## Not our own code
- GothicKit/dmusic (MIT licence, C, about 6,500 lines with its synthesiser, still maintained, made for Gothic): plays styles, has no composer from templates (we don't
  need one). Read, not built or used. Worth comparing with; or a base, if PaulloDEC prefers.
- Microsoft's DLLs by `protontricks <id> directmusic`: works for other games, among them No One Lives Forever, also LithTech. A step each player has to do by hand, and not ours to ship.
  Whether this game plays that way is not tested (needs `MusicUnderWine=1`).

## Next
Compare with PaulloDEC's recordings, adjust. When it matches: ours by default on Windows too, DirectMusic kept as a choice.
