# Input module (`dinput.dll`)

A replacement for Windows' legacy DirectInput, loaded from the game folder in place of the system copy. The engine's only DirectInput import, `DirectInputCreateA`, lands here.

What it does today (v4, tested on the home PC):

- **Startup fix** (`Mode=2`): the engine's all-devices `EnumDevices` call is answered with exactly one system keyboard and one system mouse, so Windows' DirectInput never parses other HID devices (the cause of the startup crash).
- **Raw Input mouse** (`MouseRaw=1`): movement and buttons come from Raw Input on a background thread, served to the engine as one event per axis per frame, stamped with the engine's own frame clock. Works with `"InputRate"` at the game's default 0 (confirmed smooth, 18 Dec) or 1.
- **Logging** to `dinput_proxy.log` next to `CLIENT.EXE`, including one line per frame of mouse data (`DrainLogLines`).

Settings are in `dinput_proxy.ini`; see the comments there. Background: `docs/findings.md`.

| File | Role |
| --- | --- |
| `dinput_proxy.c` | `DirectInputCreateA`, the `IDirectInputA` wrapper, logging, settings |
| `device_proxy.c` | `IDirectInputDevice2A` wrapper, mouse frame logging, merging and retiming |
| `rawmouse.c`, `rawdecode.c` | Raw Input thread, buffer, and report decoding |
| `coalesce.c` | Merging of movement events (pure logic, unit tested) |
| `test/` | Unit tests, run natively with `make test` |

Planned next: logging off by default, controller support (XInput or SDL3) presented as one joystick, fixed English key names.

## Screen fix (v5)

On PCs where the game gets a 32-bit screen, the 1.13 renderer still tells the
engine the screen is 16-bit, so menu backgrounds and videos come out as rainbow
noise squashed into the left half of the screen. `screenfix.c` catches the
engine's lookup of `RenderDLLSetup` in `d3d.ren` (US 1.13 only, checked by its
build stamp), then wraps the renderer's LockScreen/UnlockScreen: the engine
draws into a 16-bit scratch buffer, which is converted to the real 32-bit screen
on unlock. On a 16-bit screen nothing changes. Setting: `[Screen]
Fix32BitScreen` in `dinput_proxy.ini`. Details in `docs/findings.md`.
