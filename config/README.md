# Config changes

Settings the patch applies to the game's config files. Edits are made line by line, never by replacing whole files.

| File | Setting | Value | Why |
| --- | --- | --- | --- |
| `autoexec.cfg` | `InputRate` | `1` | Turns off the engine's 60 ms mouse smoothing; needed with the input module. Must be set here, because `autoexec.cfg` is read after `default.cfg` |
| `default.cfg` | `MaxFPS` | `60` | Engine frame cap until the frame-rate bugs are fixed (from Felizpe's findings) |
| `default.cfg` | `LodOffset` | `-800` | Keeps detailed enemy models at a distance (from Felizpe's findings) |
| `default.cfg` | `##joystick` bindings | removed | Until controller support lands in the input module |

For debugging, these hidden settings write a flushed `error.log`: `"ErrorLog" "1"`, `"AlwaysFlushLog" "1"`, `"RenderDebug" "5"`.
