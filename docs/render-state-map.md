# Render-state map of the original renderer (d3d.ren, US 1.13)

Written 19 Dec 2026 from a Ghidra decompilation of the original `d3d.ren` (image base 0x10000000).
Every statement below cites the function it comes from. Where something is inferred rather than
read from code, it says so. Reference only: nothing here is compiled into Ringmaster.

How it was made (reproducible, see `tools/ghidra/README.md`): Ghidra 12.2 headless, auto-analysis,
then `ApplyNames.java` applies the names from `docs/findings.md` / `docs/world-data.md`, the
renderer's 109 console variables (table 0x100443d0..0x10044c54, 20-byte records
`{name, int*, float*, default (float bits), 0}`, labelled `cv_<Name>`) and Direct3D 6 interface
types, so device calls decompile as `g_D3DDevice->lpVtbl->SetRenderState(D3DRS_..., value)`.
`trace_states.py` / `state_table.py` then list every state write reachable from a function, following
direct calls and function pointers passed as arguments (most passes draw through
`VisList_ForEach(list, ctx, draw_fn)`). Decompiled excerpts of the frame path: `docs/decomp/d3d/`.

## Direct3D version and vertex format

- Direct3D **6**: the binary contains IID_IDirect3D3, IID_IDirectDraw4, IID_IDirect3DTexture2 and
  IID_IDirect3DHALDevice, and no Direct3D 7 IIDs. The device (`g_D3DDevice`, 0x1016722c) is an
  IDirect3DDevice3 (SetRenderState at vtable +0x58, SetTextureStageState +0xa0, DrawPrimitive +0x70).
- Every 3D draw found on the frame path uses `DrawPrimitive(..., FVF 0x1c4, ..., flags 0x1c)` or
  `flags 4`: pre-transformed vertices (XYZRHW | DIFFUSE | SPECULAR | TEX1, 32 bytes) and
  D3DDP_DONOTCLIP | DONOTUPDATEEXTENTS | DONOTLIGHT. The renderer transforms, lights and clips in
  software; the device only rasterises. So no D3D lighting, material or transform state matters for
  the 3D passes (SetTransform is called once per frame in `RenderSceneBody` 0x1001c270 with an
  identity world matrix, but it has no effect on XYZRHW vertices).

## Device defaults

Set once when the device is created (`TryD3DDevice` 0x1001f710, block after the viewport setup):

| State | Value |
|---|---|
| TEXCOORDINDEX stage 0 / 1 | 0 / 1 |
| FOGTABLEMODE | 3 (LINEAR) |
| FOGENABLE | 0 (switched per frame from `cv_FogEnable`, see 0x1001f230) |
| ANTIALIAS | 0 |
| CULLMODE | 1 (NONE) |
| COLORKEYENABLE | 0 |
| ZENABLE | `DAT_1016721c` (= 1, set just before in the same function) |
| ZWRITEENABLE | 1 |
| ZFUNC | 4 (LESSEQUAL) |
| SPECULARENABLE | 0 |
| SUBPIXEL | 1 |
| SHADEMODE | 2 (GOURAUD) |
| TEXTUREPERSPECTIVE | 1 |
| DITHERENABLE | 1 (later from `cv_Dither`) |
| TEXTUREADDRESSU / V | 1 (WRAP) |
| stage 0 colour / alpha | `SetStage0Modulate` (0x1001acd0): COLOROP MODULATE(TEXTURE, DIFFUSE), ALPHAOP MODULATE(TEXTURE, DIFFUSE). With `UseDX6Commands 0` (default 1) it sets the legacy TEXTUREMAPBLEND = MODULATEALPHA instead. |
| WRAPU / WRAPV | 0 |
| FILLMODE | 3 (SOLID) |
| MIPMAPLODBIAS | `cv_MipmapBias` |
| SRCBLEND / DESTBLEND | 5 SRCALPHA / 6 INVSRCALPHA |
| stage 1 COLOROP | probe MODULATE, then DISABLE (`0x1000c6b0` / `0x1000c6d0`, around ValidateDevice) |

Two capability probes follow: `0x1000c6b0` + ValidateDevice sets `DAT_10167054` (two-texture
modulate works: detail textures), and `State_AdditiveProbeBegin` (0x1001ad60: blend on, z writes off,
SRCALPHA / **ONE**) + ValidateDevice sets **`DAT_1016709c` = additive blending works**. Several passes
only switch to additive when `DAT_1016709c == 1`. `DAT_10167210 = cv_Force1Pass` (default 0): two-pass
lightmapping.

**States the renderer never writes** (searched over all 623 functions), so the Direct3D defaults
apply (DirectX SDK `D3DRENDERSTATETYPE` reference): ALPHAREF 0, **ALPHAFUNC D3DCMP_ALWAYS**,
STENCILENABLE FALSE, TEXTUREFACTOR, ZBIAS 0. Consequence: ALPHATESTENABLE, which `0x1001e2d0` and
the mirror code toggle, **never rejects a pixel in the original** (an alpha test with ALWAYS passes
everything). Texture holes in the original are made by **blending**, not by alpha testing.

ALPHATESTENABLE writes: 0 in `0x10011b10`, `0x100131a0`, start of `0x1001e2d0`; 1 at the end of
`0x1001e2d0`. Nothing else.

## Textures with an alpha mask

`Tex_Build` (0x10025010) picks a texture "kind" from TextureData flags (+0x14): flag 0x2 (alpha mask)
-> kind 0, else 1 (or 2 for the master palette). `ChooseTextureFormats` (0x10022d50) chooses each
kind's pixel format with `FindTextureFormat` (0x10023750) from the device's enumerated formats; for
kind 0 the request list is, first match wins: R8G8B8 with alpha (only when `cv_32BitTextures`), **R4G4B4
with alpha (ARGB4444)**, R5G5B5 with alpha (1555), R3G3B2 with alpha (8332). A format qualifies by
its R/G/B bit counts, DDPF_ALPHAPIXELS set and DDPF_LUMINANCE (0x20000) clear. So on any device that
offers 4444, alpha masks keep all 4 bits. `cv_Texture4444` is not read on this path.

## Legacy TEXTUREMAPBLEND in the world draw

The world polygon drawers (0x10001180, 0x10001d80, 0x100042f0, 0x100069b0, 0x10007a90,
0x10008b40) switch TEXTUREMAPBLEND to 1 (DECAL) with blending on for a blended pass, then back to
**4 (MODULATEALPHA)** with blending off. They do this whatever `UseDX6Commands` is. The DirectX
reference gives MODULATEALPHA as colour = diffuse x texture, alpha = diffuse alpha x texture alpha;
DECAL as colour = texture, alpha = texture alpha. MODULATEALPHA is the same combine as
`SetStage0Modulate`'s stage states, so after any world draw stage 0 is "texture x diffuse" for colour
and alpha, either way.

## Frame order and states

`r_RenderScene` (0x1001d420) -> `SetupSceneView` (0x100198c0, stores `g_SceneDesc`, sets
`TransWM_VertexAlpha` 0x101666f0 = 0xff) -> `RenderSceneBody` (0x1001c270):

1. SetTransform world/view/projection (identity-based; no effect on pre-transformed vertices).
2. Draw mode 2 (object list, SceneDesc +0xe0): object handlers only, fog forced off for the passes.
   Draw mode 1: visibility walk and world (`0x10036db0` -> `0x10036df0` -> `VisWalkNodeObjects`
   0x100362f0, which also calls each visible object's type handler), sky (`DrawSky` 0x1001eed0: z test
   and z write off, sky fog range; pieces in list order; a world model whose first polygon has
   surface flag 0x8, a polygrid with alpha byte (+0x3b) below 255, or a sprite is drawn between
   `State_BeginTranslucent` / `State_EndTranslucent`; going back to an opaque piece it first sets
   SRCALPHA / ONE, which then stays set with blending off until a later pass sets its factors;
   restores z and the fog range), mirrors/portals
   (`0x10011b10`: ZFUNC ALWAYS / NOTEQUAL tricks, restores LESSEQUAL and SRCALPHA / INVSRCALPHA),
   lightmaps (`DrawLightmapPass2` 0x1000c6f0: blend on, DESTCOLOR (or ZERO) x src + SRCCOLOR x dest,
   restores SRCALPHA / INVSRCALPHA and the saved blend enable; or `DrawLightmap1Pass` 0x100325d0).
3. Resting state entering the passes: **blend off, z test on, z write on, SRCALPHA / INVSRCALPHA,
   stage 0 texture x diffuse (colour and alpha), alpha test irrelevant, fog per `cv_FogEnable`.**
4. `DrawScenePasses` (0x1002bdc0), below.
5. Light add (SceneDesc +0x5c..+0x64 > 0.001 and `cv_LightAddPoly`): fog off, z off, z write off,
   blend on, **ONE / ONE**, 4-vertex fan over the view rect, colour = add x 255; then blend off, z on,
   z write on, SRCALPHA / INVSRCALPHA, fog back. (`RenderSceneBody`, after the passes.)

### DrawScenePasses (0x1002bdc0)

Between passes it calls RenderStruct +0x30 (a no-op in the engine). "Sets" lists the pass's own
writes, including its callees; "Leaves" is the state the next pass inherits.

| # | Function | Draws | Sets | Leaves |
|---|---|---|---|---|
| 1 | `SurfSprites_CheckReset` 0x100161c0 | nothing (resets the surface-sprite cache when `cv_SurfSprites` changed) | - | resting |
| 2 | `Pass_SolidModels` 0x1002b7d0 | VS_MODELS (or the close list) | SRCALPHA / INVSRCALPHA; per model: chrome second layer saves ALPHABLENDENABLE (GetRenderState), blends SRCALPHA / INVSRCALPHA, restores it; FILLMODE restored; blob shadow saves and restores blend, z write, fog | resting |
| 3 | `Pass_WorldModels` 0x10030aa0 | world models whose first polygon's surface lacks flag 0x8, drawn now (`0x10030900`); the others are only put in the translucent list (context +0x2b8) | none found in `0x10030900`'s call tree (texture binds only; how world-model lightmaps are added was not traced) | resting |
| 4 | `Pass_PolyGrids_a` 0x1002d8e0 | polygrids (opaque) | texture only | resting |
| 5 | `Pass_CanvasesSolid` 0x100268d0 | canvases without byte +0x134 bit 0x10 | `CanvasDefaults_Opaque` 0x10025a80 (blend off, z on, z write on, SRCALPHA / INVSRCALPHA) before each, then whatever the game's canvas code set through the interface (`0x1016a0d4..e4`); fog off while drawing | **whatever the last canvas set** (normally the opaque defaults) |
| 6 | `State_BeginTranslucent` 0x1001ade0 | - | **blend on, z write off, SRCALPHA / INVSRCALPHA** | translucent state |
| 7 | `Pass_PolygonDecals` 0x1002ba70 | flat sprites queued per visible world polygon (`QueuePolygonDecals` 0x1000d460 walks polygon +0x00 -> chain at +0x10c into 0x101208b8[1024]) | texture only | translucent |
| 8 | `Pass_TranslucentModels` 0x1002b840 | VS_MODELS_TRANSLUCENT | SRCALPHA / INVSRCALPHA; model internals as row 2 (saved and restored) | translucent |
| 9 | `Pass_Particles` 0x1002c150 | particle systems | none found | translucent |
| 10 | `Pass_PolyGrids_b` 0x1002d990 | polygrids (translucent list) | none found | translucent |
| 11 | `DrawLineSystemLists(0)` 0x10027890 | line systems, normal list | DESTBLEND INVSRCALPHA; fog off while drawing (if on), back on | translucent |
| 12 | `DrawLineSystemLists(1)` | line systems, additive list | DESTBLEND **ONE** if `DAT_1016709c`, else INVSRCALPHA; fog off/on; **DESTBLEND back to INVSRCALPHA** at the end | translucent |
| 13 | `DrawTranslucentWorldModels` 0x10030ce0 | the translucent world-model list (row 3), via `VisList_ForEach` -> `0x10030d00` -> `TranslucentWM_Walk` 0x10030db0 | **none** (texture only) | translucent |
| 14 | `Pass_CanvasesBlended` 0x10026980 | canvases with bit 0x10 | `CanvasDefaults_Blend` 0x10025b50 (blend on, z on, z write off, SRCALPHA / INVSRCALPHA) then the game's settings; fog off while drawing | last canvas's |
| 15 | `DrawSpriteLists` 0x1002fd00 | sprite lists, each depth-sorted by `0x1002fed0`: normal (z on); glow (SRCALPHA / ONE if `DAT_1016709c`); glow without z; normal without z | SRCALPHA, DESTBLEND ONE / INVSRCALPHA, ZENABLE 0 / restored | translucent |
| 16 | `State_EndTranslucent` 0x1001ae20 | - | **blend off, z write on** | resting |
| 17 | `DrawClosePass` 0x1002b9a0 (if `cv_ReallyClose` and not in a mirror, `DAT_1016655c`) | clears **depth** over the view rect (viewport Clear flags 2), `g_ReallyCloseActive` = 1, then: solid models, solid canvases, `State_BeginTranslucent`, line systems 0 and 1, translucent models, blended canvases, sprites, `State_EndTranslucent` | as the rows above | resting |

Close pass notes: no world models, polygrids, particles, decals or translucent world models; line
systems come before translucent models there (the reverse of the main sequence).

`VisList_ForEach` (0x10035980, previously named "WalkLights" in findings.md) calls the draw function
for each list entry in list order, with one filter: visible (flag 0x1), or flag 0x400 while drawing a
mirror (context +0x454), and not flags2 (+0x2c) 0x8 in a mirror. **It does not sort.** Only sprites
are sorted (0x1002fed0). The translucent world models are drawn in the order they were added.

## The translucent world-model walk (0x10030db0)

Per polygon of the model's BSP (walked from the root node with an explicit stack):
- skip polygons whose surface has flag **0x4** (invisible); skip portal polygons when portals are on
  (`DAT_10167220` and surface +0x58 != 0x7fff);
- vertices: position from the point, colour = the polygon vertex's colour bytes through
  `LightScaleTabR/G/B` (0x10166cac..: i x global light scale, rebuilt in `r_RenderScene`), alpha =
  `TransWM_VertexAlpha` (always 0xff), UV = the vertex's texture UV (scaled to the texture);
  no lightmap;
- transform and clip in software (`0x1000a8d0`, `0x1001e6a0`), bind the surface's texture, then
  `DrawPrimitive(TRIANGLEFAN, 0x1c4, ..., 0x1c)`.

The object's colour and alpha (+0x38..+0x3b) are not read anywhere in this path.

## Water surface blending: settled

State in effect when the water (a type-9 container, first polygon surface flags 0x1089) is drawn:

| | Value | From |
|---|---|---|
| Alpha blending | on | `State_BeginTranslucent` (row 6), nothing turns it off before row 13 |
| Blend factors | SRCALPHA / INVSRCALPHA | row 6; row 12 restores DESTBLEND to INVSRCALPHA after the additive line systems |
| Depth test / write | on / **off** | device default (ZENABLE 1) / row 6 |
| Stage 0 colour | texture x vertex colour | `SetStage0Modulate`, or legacy MODULATEALPHA after the world draw (same combine) |
| Stage 0 alpha | texture alpha x vertex alpha (0xff) = **texture alpha** | same |
| Texture alpha | ct_water1's 4-bit mask in an ARGB4444 texture | `ChooseTextureFormats` |
| Alpha test | no effect (ALPHAFUNC ALWAYS) | never written |
| Fog | on if the level's fog is on (vertex specular; line systems put it back on) | row 11/12 |
| Lightmap | none | `TranslucentWM_Walk` |
| Object alpha (178) | not used | `TranslucentWM_Walk` |

So the original's blending is exactly what test 68 intended: texture alpha only, src-alpha blend, no
depth writes, no lightmap. The blend states themselves are not why Ringmaster looks opaque.

### Why Ringmaster's water is opaque (found in Ringmaster's own code)

The level holds two objects for each container: the client's (flags 0x41210101, colour 255 255 255,
**alpha 178**) and the server's (flags 0x40000101, colour 0 0 0, **alpha 255**), sharing the same
geometry (findings.md, 18 Dec). Since test 65, `draw_world_models` (modules/renderer/world3d.c)
classifies a world model as see-through only when `o[59] < 255` (object alpha) and the first
polygon has surface flag 0x8. The server copy has alpha 255, so it is **not** see-through, and it is
drawn in phase 1 as a **solid, lightmapped world model** with alpha testing; ct_water1's alpha
(0.67-0.87) passes the alpha test everywhere. The blended client copy then lies on top of an opaque
copy of itself, which reads as fully opaque from above and below. This also fits test 66's report
("too opaque") arriving one build after test 65 introduced the alpha check.

### Which copy the original draws (to confirm)

The original classifies by the first polygon's surface flag only (`Pass_WorldModels`), so either
copy would go to the translucent list. Drawing both would blend the surface twice (about 1 - 0.245^2
= 0.94 coverage); Paul's vanilla screenshot (green 59.1 against 54.2 for texture x alpha) fits one
layer. The original's object walk (`VisWalkNodeObjects` 0x100362f0, confirmed in the disassembly at
0x1003632d) **stops reading a node's object list at the first object whose +0x13c is non-zero**, and
also skips objects with flag 0x1000, type 7 (polygrids, handled separately) or already drawn this
frame (+0x74 == frame stamp). Ringmaster's node walk applies none of these. Most likely the server
copies carry a non-zero +0x13c (or follow such an object in the list); **not yet confirmed**: needs
one snapshot read (below).

### Proposed change (not made; for Paul's go-ahead)

1. Walk the node object lists as the original does: stop at the first object with +0x13c != 0, skip
   flag 0x1000 and type 7, draw each object once per frame.
2. Classify world models as the original: first polygon's surface flag 0x8 -> translucent list, drawn
   after the translucent models, particles, polygrids and line systems, blended by texture alpha with
   depth writes off, skipping flag-0x4 surfaces; object alpha ignored. This replaces test 65's
   alpha < 255 rule (which existed only to keep the pier and fences from vanishing behind water;
   with the walk fixed, the pier should be drawn the original's way and its look re-checked).
3. Keep alpha testing out of anything the original draws blended, since the original's alpha test
   never rejects (ALPHAFUNC ALWAYS).

Snapshot check before building: Paul attaches any F11 snapshot taken near water (`[Debug]
Snapshot=1`); with `tools/snapshot.py`, read `u32(obj + 0x13c)` for both container objects (type 9,
same +320 WorldData) and the order of the two in their BSP node's object list. If the server copy (or
an object before it) has +0x13c != 0, point 1 alone removes the opaque copy.

## Other open items this settles or touches

- **Blood decals** (todo): the original draws flat sprites on world polygons from per-polygon lists
  (polygon +0x00, chained through +0x10c), queued by `QueuePolygonDecals` 0x1000d460 during the world
  draw and drawn by `Pass_PolygonDecals` (row 7) with the translucent state. Worth reading next,
  since Ringmaster's splats vanish after one frame.
- **Canvases and fences relying on alpha test** (Ringmaster tests 30/31): in the original the alpha
  test never cuts. Blood canvases with blending off would show their whole card unless the game's
  canvas code turns blending on through the interface. To check against `Pass_CanvasesSolid`'s
  interface state before changing anything.
- **Additive anything** depends on `DAT_1016709c` (the ValidateDevice probe). On hardware that
  failed it, glows fall back to normal blending; Ringmaster can treat it as always 1.
- findings.md calls 0x10166920 the "mirror flag"; the console-variable table names that float
  `VisInterval` (default 1). The walk's mirror test is `context +0x454`. To be reconciled when the
  mirror code is read.
