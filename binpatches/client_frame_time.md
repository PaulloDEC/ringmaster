# client.exe: 1 ms minimum server frame time (was 10 ms)

Target: `client.exe`, US 1.13, SHA-256 `16131ccf2f80a7569a347f8311158b38bab816e6d08a0c1d9a6e861df472f156`.
Result SHA-256: `fefa58486ed15311bcf67fcd387a5e1dfdaa54a25cac6e7c94995f0e6248f287`.

| File offset | Original | New | Instruction |
| --- | --- | --- | --- |
| `0x664ba` | `c0 78 d3 01` | `f4 74 d3 01` | `fcom dword ptr [0x1d378c0]` -> `[0x1d374f4]` |
| `0x664cf` | `c0 78 d3 01` | `f4 74 d3 01` | `fld dword ptr [0x1d378c0]` -> `[0x1d374f4]` |

`0x1d378c0` is a float 0.01 (left alone); `0x1d374f4` is an existing float 0.001 in `.rdata`.
client.exe has no relocation table (fixed base).

## Why

client.exe carries its own copy of the server engine (`0x1d06360`, same code and "Game time" debug
text as server.dll's `0x1002a10d`), and that copy is what runs in single player: patching only
server.dll (server_frame_time.md) changed nothing (PaulloDEC, 19 Dec: intro still 1:05 at 120 fps). It
clamps each server frame's delta to 0.01..0.2 s and adds it to the game time, so above 100 fps game
time runs fast (20% at 120 fps: 1:19 -> 1:05). Animations switching early (the fortune teller's
"pops") and voice lines cut off by the next one come from this. Same 1 ms floor as the server.dll
patch; the 0.2 s ceiling is unchanged.
