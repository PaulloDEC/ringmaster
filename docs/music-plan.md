# Replacing DirectMusic (research, 23 Dec 2026)

Question (Paul): how hard would our own music player be, the way we replaced the renderer? Answer: much smaller. Nothing is built into Ringmaster yet.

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

## The test (`tools/music_probe`)
A player of 164 lines, written from scratch, reads the game's files and writes a WAV. Eight pieces tried: all played, 4 notes in about 6,700 outside every
key range, 28 voices at most, over 100 times faster than real time. Not judged yet against the original by ear.
Over all files 99.4% of the chord notes land in a key range with the chord's root at 0. Other roots score nearly as well, so the root is NOT proven by this.

## What is still open
1. **Faithfulness.** No recording of the original here. Needed: the synthesiser's curves (volume, envelopes), the root, the order in which patterns and
   variations are picked (never the same twice?), what is cut at a change of intensity. Reference: a loopback recording from Paul's Windows PC, or a debug build
   that logs the notes DirectMusic plays.
2. **boss1** uses five General MIDI instruments from Windows' own bank (`gm.dls`, Roland; can't be shipped). On Windows the file is there; on the Deck a free
   replacement or leaving them out. `song5-8` asks for three instruments its bank doesn't have (82 notes).
3. Several banks share one id (5 ids for 16 files), so they must be found by folder, not by id.

## Where to cut in
Preferred: at the game's own small functions (load, compose, start, stop, volume, pause), like the other cshell fixes in the proxy. The playlist above stays the game's,
so saves, level scripts and the console keep working. The alternative, posing as DirectMusic's COM objects, is more code for no gain.
Sound output on a thread of its own, separate from Miles.

## Not our own code
- GothicKit/dmusic (MIT licence, C, about 6,500 lines with its synthesiser, still maintained, made for Gothic): plays styles, has no composer from templates (we don't
  need one). Read, not built or used. Worth comparing with; or a base, if Paul prefers.
- Microsoft's DLLs by `protontricks <id> directmusic`: works for other games, among them No One Lives Forever, also LithTech. A step each player has to do by hand, and not ours to ship.
  Whether this game plays that way is not tested (needs `MusicUnderWine=1`).

## Steps
1. Player module with an offline test (every style, no lost notes). 2. Reference from Windows, adjust. 3. Hook into the game, behind a setting: on by default on the
Deck, optional on Windows (there it could later replace DirectMusic too). 4. boss1's instruments.
