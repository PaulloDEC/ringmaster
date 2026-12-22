Experiment for docs/music-plan.md: plays the game's music files without DirectMusic, into a WAV.
`gcc -O3 -ffast-math -o probe probe.c -lm`, then `probe <music folder> <style.sty> <seconds> <out.wav> [seed]`. Needs the game's Music folder; no game files here.
