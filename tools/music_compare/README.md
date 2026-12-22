`music_compare.exe`: how close is Ringmaster's music player to the original? Runs on Windows, in the game's folder.

DirectMusic picks its patterns by chance, so two recordings of a piece never match. Here a tool in DirectMusic's message stream writes down every note while the sound output is recorded; then our player performs exactly those notes, and the two sounds are laid over each other. What's left is a real difference.

- `music_compare.exe`: all 46 pieces, 30 seconds each, about 26 minutes. `-s 60`: longer. Names (`song1-2`, or `song1` for all of a song): only those.
- `music_compare\send_to_claude.zip`: report, details and note list of every piece, and the originals as small mono files. `music_compare\wav`: both versions in full.
- Report: "alike" = share of the time in which the tone is within 3 dB; "waveform" 1 = the same; "notes wrong" = notes that don't fit our reading of the file.

`make` builds it (mingw). `selftest.c` checks the analysis with differences put in on purpose. `--ours` lets our own player stand in for DirectMusic (works under Wine). The recording of real DirectMusic can only be tested on Windows.
