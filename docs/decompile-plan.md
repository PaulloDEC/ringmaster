# Plan: decompile the original renderer (d3d.ren, US 1.13) as reference

Agreed with PaulloDEC, 18 Dec 2026: next session, before more renderer fixes. Reason: too many fixes
were built on partial understanding (water took tests 64-68). Work from the original's code
first, then implement once.

Rules
- Reference only: decompiled output lives in the repo as documentation, never compiled into
  Ringmaster (clean, ground-up code stays the rule).
- No game files in the repo; the d3d.ren binary stays outside it.

Steps
1. Ghidra headless in the workspace (from GitHub releases; needs a JDK).
2. Load d3d.ren (image base 0x10000000) and apply what we already know (docs/findings.md,
   docs/world-data.md): RenderStruct function table, SceneDesc, object layout, BSP / polygon /
   surface, SharedTexture / TextureData, console-variable table (0x10044xxx {name, ?, int*,
   float*, default}), object-type handler table 0x10046058, visible-set lists (VS_* names,
   context offsets), and the named functions (model lighting 0x1000fae0, close pass 0x1002b9a0,
   light add 0x1001c5e9, warble 0x100114a0 / 0x10016360, translucent world models 0x10030ce0 /
   0x10030db0, sky 0x1001eed0, ...).
3. Decompile the frame path first: RenderScene and the pass sequence at 0x1002bdc0. For each
   pass, record every render state it sets (D3DRS_*, texture stage states) and what it inherits
   from the pass before. Output: docs/render-state-map.md.
4. Settle open items against it, in order: water surface blending (inherited state after the
   line-system passes; is it really texture alpha only?), polygrids, animated textures, decals,
   the remaining visual differences.
5. Only then change Ringmaster's renderer, citing the decompiled function for each change.

Notes
- Behaviour driven by the engine or game (client.exe, cshell.dll) still needs their code: e.g.
  underwater = game-set FOV, light add and fog. Decompile those parts on demand.
- Direct3D 6 defaults (texture-stage states not set explicitly) must be taken from the D3D6
  documentation, not assumed.
