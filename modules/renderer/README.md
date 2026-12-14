# Renderer (`d3d.ren`) — not started

An OpenGL 3.3 core replacement for `d3d.ren`, behind the same exported interface (`RenderDLLSetup`, `GetSupportedModes`, `FreeModeList`). Targets: any resolution, aspect-correct FOV, HUD and 2D scaling, menus at full rate, MSAA and anisotropic filtering.

First jobs:

1. Find out why the original renderer rejects every device on Windows' own DirectDraw (`"RenderDebug" "5"`, and a comparison with what dxwrapper reports). If one small fix gets it running, Phase 1 ships on that.
2. Map the function table the engine fills through `RenderDLLSetup`.
