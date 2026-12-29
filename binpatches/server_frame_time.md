# server.dll: 1 ms minimum server frame time (was 10 ms)

Target: `server.dll`, US 1.13, SHA-256 `93178237bf15f09b5f9316232309d30df623a9c62cc296874dd83c51aa5e40bf`.
Result SHA-256: `2eb4c2a65bce65a36d3f7bfa26c5cce6e51904395c0f5191276280b0997d0b2a`.

| File offset | Original | New | Instruction |
| --- | --- | --- | --- |
| `0x2a252` | `18 22 04 10` | `00 22 04 10` | `fcom dword ptr [0x10042218]` -> `[0x10042200]` |
| `0x2a265` | `18 22 04 10` | `00 22 04 10` | `fld dword ptr [0x10042218]` -> `[0x10042200]` |

`0x10042218` is the float 0.01 (shared by 13 references, so not changed itself); `0x10042200` is an
existing read-only float 0.001. Both operands are in the relocation table.

## Why

The server's frame update (`0x1002a10d`) measures the frame with timeGetTime (`0x1002ee80`), then
clamps the delta to 0.01..0.2 s and adds it to the game time (`+0x20c`); objects, scripts and
cutscenes run on that time. Above 100 fps every frame counts 10 ms however short it was, so game
time runs fast: 10% at 110 fps, 20% at 120 fps. PaulloDEC's measurement: the fortune-teller intro took
1:11 instead of 1:19 at ~110 fps, and dialogue overlapped more at 120. With the floor at 1 ms game
time follows real time up to 1000 fps; the floor stays above 0 because timeGetTime counts whole
milliseconds (a 0 ms frame is possible). The 0.2 s ceiling is unchanged.

Probably also behind the "high frame rates break gates and drowning" notes from Felizpe's patch.
