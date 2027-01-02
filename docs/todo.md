# Open issues (from testing, 14 Dec 2026)

Fixes to existing features, to look at before new ones.

1. (test 15: pointer-check cache, vertex arrays) **Performance back to 50-60 fps with models on.** Likely causes: models are drawn with
   immediate-mode GL and posed on the CPU every frame; `ok_ptr` (VirtualQuery, a system call)
   runs about ten times per model per frame; the node walk visits every BSP node.
   Ideas: cache validated pointers per ModelData, draw from vertex arrays, measure with the
   `perf:` log line and `Models=0`.
2. (test 15: engine pose pair) **Fortune teller "pops" between animations** in the intro cutscene. The renderer only uses
   the current animation (`+0x178` / `+0x180`). The object also holds the previous
   animation (`+0x16c` / `+0x174`) and a blend value (`+0x184`); the engine probably blends
   from the old animation into the new one. Implement that transition.
3. (test 15: ViewModelFlip=0) **First-person weapon is mirrored** (player is left-handed). The weapon arrives in draw
   mode 2 after the world. It probably needs a different mirror from world models (try the
   z mirror for view models only).
4. (test 17: hidden node list at +0x194) **Two overlapping player models when a cutscene camera shows the player.** The F11
   snapshot has two client copies of `PABLO.ABC` at the player (flags 0xe208a and 0xac8a,
   both model flags 0xffff0013), plus torso and head pieces. One of them is probably meant to
   be hidden. Compare the two objects' fields in a snapshot taken during such a cutscene.

5. (test 78: model offset +0x1a0) **Attached body parts don't quite meet** (cutscene, player torso/head on the body).
   Checked against the 15 Dec cutscene snapshot with `tools/attach_check.py`: with the
   renderer's mirroring, the torso object sits about 1.1 units from the body's Waist joint
   (offset about (-0.3, +1.0, -0.2), the same at any blend value), and the head about 1.4 units
   from the torso's Head joint. Since the error doesn't change with the blend, it's not
   timing. Suspects: a socket offset the engine adds, or a root offset in the attached model
   (the engine's evaluated root matrix for PABLO once had a (0, 0, 10) translation).
6. (test 78, probably the same cause) **Fire-spitting dogs' legs detach mid-leap** (18 Dec): when they jump at the player their legs
   separate from the body and rejoin on landing. Probably the same attachment problem as 5.
   Sky note (old): Sky layers were alpha-tested (hard holes in clouds); test 19 blends them instead.
   More (15 Dec): the body's animation puts Waist about 2 units above Root (y 1.95-1.98 across
   keyframes), and the torso object sits about 1 unit below where the renderer puts Waist. So the
   gap isn't the root offset or keyframe timing. ModelData `+0xcc` node matrices belong to
   whichever instance the engine evaluated last, so they can't be compared directly. Next step:
   find where client.exe sets an attached object's position (writes to object `+64` for
   attachments) and copy its maths: socket offset, scale, or a different blend.
   Confirmed not original behaviour (15 Dec, YouTube comparison): in the original the
   torso sits higher and further forward; in Ringmaster it sinks into the legs and leans back.
   The links between body and torso objects (body `+0x1ac`... and records like 0x18dd0a00) are
   object-to-object link lists, not attachment records with a node or offset. Next: disassemble
   the client.exe code that writes an attached object's position/rotation.

## Testing round, 18 Dec 2026 (to fix after the missing features are in)

7. DONE (confirmed by PaulloDEC 19 Dec), binpatches/client_frame_time.md: **Cutscene timing above 60 fps.** At ~110 fps the fortune-teller intro runs 1:11 instead of
   1:19; animations and dialogue drift. Suspect: the game mixes clocks. Proxy v12 gives client.exe
   a 1 ms GetTickCount, but other modules (cshell.dll, server.dll) or other timers may still use
   the 15.6 ms one, or the engine rounds each frame's time. First test: same run with
   `PreciseTimer=0`.
8. (fixed in test 21: ModelFlip=0 default) **Mirrored text on models** (logo on the floor drum). Together with 3 (weapon still
   left-handed) and 5 (torso offset), this suggests every model is mirrored left-right.
   `ModelFlip=0` (no mirror; the root's half-turn alone) should face models the right way AND
   un-mirror them. Note: test 15's right-handed weapon fix likely never applied, because the
   weapon's scene may not carry the level context the check looks for.
9. ~~Sky parallax.~~ Fixed in test 35 (confirmed 18 Dec): the sky camera moves with the player
   as in the original, pieces drawn in the original's order, sharper sky textures (stars).
10. DONE (confirmed by PaulloDEC 19 Dec): **Small animation pops** on the fortune teller: caused by the fast game time (item 7).
11. **Launcher** (psycho.exe, MFC, 1.8 MB): checks the CD (GetDriveType / GetVolumeInformation),
    writes autoexec.cfg and registry settings, and runs
    `CLIENT.EXE -windowtitle "The Nightmare Child" -rez ... ++Renderer ...`.
12. ~~Destruction effects.~~ Fixed in test 37 (debris = line-system triangles). Was: Breakable objects (metal mesh grille, boxes) vanish when
    attacked instead of bursting into polygon pieces. The pieces are probably drawn by an
    object type the renderer doesn't handle yet (particle system, or another canvas path).
    Needs an F11 snapshot taken while pieces are flying.
13. ~~Blood fine-tuning.~~ Test 43 fixed the real causes (camera-facing cards, original blend
    defaults); confirmed 18 Dec. Was: Tests 31/32 colour-key black and blend canvases by
    eye; the result looks close. If it ever looks off, trace the original's alpha-test /
    colour-key / blend state for the canvas pass instead.
14. **Performance pass (on hold, 18 Dec).** Not reproduced: the next run was steady, so probably
    something else on the PC. Kept for reference if it returns. Test 42 at 3440x1440, vsync on (99.98 Hz): frame rate
    wanders with no input, e.g. 70 to high 80s facing a wall in a corner, low 60s to high 90s in
    the enclosed opening area with no actors. At this refresh rate a frame that misses the 10 ms
    deadline waits for the next refresh, so average fps drops in steps; the question is which part
    (GAME / 3D / 2D / WAIT on the frame monitor) grows. Candidates on our side, to measure first:
    - draw_world_models walks every BSP node's object list each frame (all objects, visible or not);
    - ok_ptr region cache flushed every 256 frames (periodic spike?);
    - sky: immediate-mode drawing, a depth clear per sky piece, facing test per polygon;
    - models, sprites, ribbons and canvases all in immediate mode (glBegin/glEnd);
    - 2D layer: row comparison of the whole 16-bit screen every frame, plus partial uploads;
    - no view-frustum or PVS culling of the level or objects;
    - GPU sync stalls (glGetFloatv, glIsEnabled) in the frame.
    Data to gather: monitor screenshots during a drop, a Scroll Lock trace with the log, the same
    spot with VSync=0, and a per-stage timer breakdown inside the renderer (to add).

## Remaining visual features (18 Dec 2026)

Done: level, lightmaps, doors and moving world models, models (posed, blended, hidden nodes),
sky (layers, parallax), fog, sprites, lens flares, ribbons / streaks, sword trail, debris,
canvas particles (blood, fire, frost).

Still missing or unconfirmed (need a snapshot where each appears):
- Decals: blood splats on floors and walls. Original path found 19 Dec: per-polygon lists (polygon
  +0x00, chained through +0x10c), queued by 0x1000d460, drawn by 0x1002ba70 in the translucent
  section (render-state-map.md). Possibly canvas particles with flag 0x8 (the
  world-space, own-rotation path) or oriented sprites (flag 0x8); unknown until seen.
- Water and other polygrids (object type 7). Original: polygrids drawn in two passes (0x1002d8e0 opaque,
  0x1002d990 translucent); in the sky, alpha byte +0x3b < 255 means blended (render-state-map.md).
- Animated / panning world textures: done in test 97.
- Chrome (environment-mapped models, flag 0x20): done in test 53 (confirmed 18 Dec).
- Blob shadow under flag-0x2 models: done in test 54 (confirmed 18 Dec; size approximate).
- Mirrors and portals: DONE (confirmed by PaulloDEC 19 Dec).
- Model shadows (if KPC uses them).
- Sprite lighting: done in test 52 (light grid).
- Dynamic lights: done in test 54 (no issues seen 18 Dec; more play needed). Darkening lights: test 97. Not yet: world
  models (doors, platforms), per-vertex model shading.
- Animation smoothing for objects between server updates.

## From the settings audit (18 Dec 2026, docs/settings-audit.md)

- Gamma / brightness: Ringmaster ignores the game's Gamma setting (the original set a gamma ramp).
- Graphics options for the launcher (settings-audit.md section 10): anti-aliasing, texture filtering
  (trilinear / anisotropic / original), frame rate cap, 3D render scale, aspect choice, monitor
  choice, resizable window.
- Frame-rate cap: examine the engine's MaxFPS (Felizpe: high frame rates break gates and drowning). Checked 21 Dec by PaulloDEC: the whole Starbearer chapter (about a quarter of the game, much water
  and many doors/gates) at high frame rate with the client.exe frame-time patch: drowning time normal, gates and doors
  behave normally. Marked sorted; reopen if a later chapter shows otherwise.
- New launcher: write autoexec.cfg directly with a backup, enforce the required values (
  CanvasParticles 1, c_AllowBlood 1, RenderDLL d3d.ren), reset the dead renderer switches, show
  what differs from the defaults, "Reset to Ringmaster defaults".
- Test on Windows 10/11: Miles 3D sound providers, DirectMusic music.
- Dead options in the in-game Options menus: done 2 Jan, findings.md (end).

## Alt-tab crash (reported 18 Dec 2026)

- Probably fixed by test 56 (same renderer restart as a resolution change); test 57 logs focus changes. The game crashed soon after alt-tab or any switch away from it (Ringmaster renderer, fullscreen
  borderless). Needs a log from a run that crashed this way.

## Launcher test 1 feedback (18 Dec 2026)

- Fixed in launcher test 2: scrolling left old text behind; profiles (profiles\<name>.cfg) now
  read and written; Check tab flags autoexec.cfg / profile mismatches.
- Fixed in renderer test 56: crash after a mid-game resolution change (back-buffer count).
- Confirmed 18 Dec (PaulloDEC): launcher test 2 + renderer test 56 work; Check tab fixed the mismatch,
  profile pick no longer crashes.

## Bugs reported 18 Dec 2026 (evening)

- Lens flares can draw over the first-person weapon: test 57 (close pass), to confirm.
- Model shading by location: test 57 uses the light grid at the model (as the original), to
  confirm. Still to copy: the original's per-vertex front lighting (light 128 units towards the
  camera).
- Weapon field of view: a separate FOV for the first-person weapon, so a wide FOV doesn't show
  the unmodelled parts of weapon models. Natural place: the new close pass (own projection).

## Test 57 feedback (18 Dec 2026)

- Lens flares over the weapon: fixed (confirmed).
- Models never shaded in test 57 (even grid colour, grid is mostly 255): test 58 lights models
  per vertex as the original. Compare against vanilla in the same dark spot.
- Alt-tab from menus: crash as before; from in-game: couldn't leave (focus pulled back). Test 58
  stops the focus pulling and keeps one log across renderer reloads; menu crash needs that log.
- Launcher: first tab blank until switching tabs: launcher test 4.

## Test 58 feedback (18 Dec 2026)

- Model shading wrong in 58 (camera-side light on every model). Researched in full (findings.md),
  test 59 implements it: ambient + directional from a fixed world direction above, 16 bands;
  flag-0x8 models keep the camera-side per-vertex path. Open: does the flag-0x8 path add the
  ambient A; console variable 0x100443cc (zeroes A for flag-0x4 opaque objects) not identified.
- Alt-tab: window still stays in front (in game and menus); waiting for test 58's full-run log.
- Launcher: previous tab's controls linger after switching: launcher test 5 repaints the window.

## Alt-tab: fixed (18 Dec 2026, renderer test 63)
- Fixed: renderer stays loaded, focus watcher fallback, one-pixel Overscan (on by default).
  Watch the frame monitor for any pacing/latency change from Overscan (DWM may compose the window).

## Missing chrome on some levels (original data bug; leave as-is for now, PaulloDEC 18 Dec 2026)
- Four worlds (incl. R1M1b) set WorldProperties EnvironmentMap = `Textures\Chrome.dtx`, which
  does not exist (only `textures\r1m2\CHROME.DTX`). The engine's EnvMap then stores no texture,
  so weapons have no chrome there, in the original game too. Possible later "original bug fix"
  option: fall back to `Textures\metal2.dtx`. See docs/findings.md.

## Comparing with the original renderer
- tools/start_original_renderer.bat swaps in d3d_original.ren (the US 1.13 d3d.ren) as d3d.ren,
  runs the game, and restores Ringmaster's renderer afterwards. Do not use RenderDLL for this:
  the engine saves it to autoexec.cfg and the profile and reloads the renderer on restarts.

## Next session (18 Dec 2026): decompile the original renderer first
- See docs/decompile-plan.md. Water is parked at renderer test 68 (surface placement, tint and
  wave fine; PaulloDEC reports the surface still looks fully opaque from above and below).
- 19 Dec: decompilation done (Ghidra 12.2, tools/ghidra), docs/render-state-map.md written. Water:
  the original's blending is texture alpha / SRCALPHA-INVSRCALPHA / no depth writes, as test 68
  intended. Ringmaster's opacity comes from drawing the container's server copy (alpha 255) as a
  solid world model since test 65 (+0x13c marks server copies; the black alpha-255 container is
  the client's). Renderer test 69: object walk as the original. Needs PaulloDEC's in-game check (water
  above/below, pier, fences, doors).

## PaulloDEC's list (19 Dec 2026), ranked by how much the d3d.ren decompilation helps
Water confirmed fixed by test 69. Snapshots wanted for 1-3 (character select, intermission, fortune teller).
1. (test 70: skybox, confirmed; test 71: see-through heads after the cube) Character select: no backdrop (should be a starry nebula, four coloured sections). Draw mode 2:
   original's path in RenderSceneBody 0x1001c270 (0x1001dc90 / 0x1001e2d0, object handlers, passes).
2. (test 72: [Display] PortraitZoomOut=110. Test 70: no Hor+ for part-screen views; 2D behind object lists. Backdrop fixed; PaulloDEC 19 Dec: still very slightly cut at head and feet. Ringmaster now projects exactly as the original (0x10016b60), so this is the game's framing at 16:9; compare with vanilla, then consider an optional fit) Intermission screen: player model too large (head off the top) and black backdrop instead of
   alpha. Draw mode 2 view rect / FOV (SetupSceneView 0x100198c0) and what the original clears.
3. (test 72: flag-0x200 lighting as the original; model back faces culled) Fortune teller: gold mirror frame now too dark; crystal ball surface looks wrong. Check model
   lighting (DrawModel 0x1000fae0), chrome (0x1002ac50) and see-through model order against the code.
4. DONE (test 82, confirmed 19 Dec: camera-facing ribbons). (test 71: line segments drawn, [Display] LineScale. 19 Dec snapshot: the tracers are ribbons with the original's geometry; need PaulloDEC's screenshot to see what looks thin) Projectile streaks too thin at high resolution: find the original's primitive/width; add an
   option to scale thickness with resolution.
5. Body parts detaching (player waist, enemy legs mid-animation): items 5/6 above; compare posing
   with 0x10034e90 and client.exe's attachment placement.
6. Other liquids (poison etc.): surfaces may be fixed by test 69; check. Dive effects are cshell's.
7. Missing chrome on some levels: optional fallback to Textures\metal2.dtx (no decomp needed).
8. Frame rate tops out ~115 fps: frame pacing (MaxFPS, engine clock, present); client.exe main loop.
9. DONE (confirmed by PaulloDEC 19 Dec): Cutscene timing above 60 fps (client.exe frame-time patch).
10. DONE (confirmed by PaulloDEC 19 Dec), test 80: Object-list scenes (character select, intermission): the original runs every listed object
   through its handler and the full pass sequence, so the scene's own lights (intermission: white,
   red, green, blue type-4 lights) colour the models. Ringmaster draws models only, at a fixed light.

## PaulloDEC's additions (19 Dec, later)
11. DONE (confirmed by PaulloDEC 19 Dec): Hitch the first time a blood spray appears. Found: the renderer wrote an automatic ~200 MB
    snapshot at the first splat when [Debug] Snapshot=1 (test-48 diagnostic). Removed in test 74
    (built, not packaged). If a smaller hitch remains: first-use texture work (black-keyed canvas
    copies, tex_keyed) is the next suspect.
12. DONE (confirmed by PaulloDEC 19 Dec) (smooth once game time was fixed): Cutscene cameras less smooth than mouse look. Mouse smoothness came from the input side (1 ms
    clock, Raw Input); cutscene cameras are moved by game code. Test 74 adds a MOVE line to the F10
    monitor (camera position updates per second while it travels, STILL %, UNEVEN %). PaulloDEC: watch it
    during a cutscene pan. If updates arrive at a fixed rate below the frame rate (e.g. 30/s), the
    fix is interpolation between updates (todo: "animation smoothing between server updates");
    if every frame moves but unevenly, it's the game's timing (todo 7).
13. DONE (test 82, confirmed 19 Dec): Projectile streaks were thin because camera-facing ribbons (segment
    flag 0x2) were drawn flat; fixed as the original.

## Next best tasks (assessed 19 Dec)
1. (test 75: decal pool as the original) Blood decals that vanish after one frame (todo "Decals"): the original draws flat sprites from
   per-polygon lists (polygon +0x00, chain +0x10c; QueuePolygonDecals 0x1000d460, Pass_PolygonDecals
   0x1002ba70). The engine probably moves each splat into its polygon's list and frees the object,
   which would explain the one-frame lifetime Ringmaster sees. Check polygon +0x00 in a snapshot
   taken after shooting a wall; then draw from those lists. Big visible win, renderer-side, code known.
2. Frame rate tops out ~115 (PaulloDEC's list 8): likely the engine's MaxFPS limiter waiting in whole
   milliseconds (a 120 cap needs 8.33 ms; whole-ms waits give 111 or 125 fps, averaging between).
   To confirm in client.exe's main loop (decompiled; MaxFPS clamp near the GetTickCount read).
3. Object-list lighting (todo 10): the intermission's coloured lights, straight from the decomp.
4. Detaching body parts (todo 5/6): biggest remaining bug; client.exe attachment placement plus the
   original's node matrices (0x10034e90).
5. Chrome fallback to Textures\metal2.dtx (PaulloDEC's list 7): small, optional.

## Camera smoothness and the frame-rate ceiling (19 Dec, from client.exe)
- Test 77 monitor: CAMERA line = camera updates per second (rotation OR position changed) and
  STILL % (frames, while the camera moves, where it didn't change); UNEVEN line = frame-to-frame
  variation of turn speed and of travel speed. Counts any motion over 1 deg/s or 2 units/s (test
  74's MOVE needed 30 units/s and VIEW 20 deg/s, so slow pans read as still). Only the first main
  3D view per frame counts; jumps over 30 deg / 500 units are cuts.
- Engine object smoothing: client.exe 0x1cf2500 moves each object part of the way to its latest
  server position (linear) and rotation (slerp) every frame, over the time left until the next
  update, but only when the console variable `Prediction` is non-zero (0x1d4b68c, zero-initialised:
  off unless a config sets it). Server updates arrive `UpdateRate` = 10 times a second (0x1d41adc,
  default 10). So with Prediction off, anything the server moves (cutscene cameras included, if
  they follow a server object) changes 10 times a second. Next: PaulloDEC reads CAMERA during a cutscene
  pan; if ~10/s with STILL high, try `Prediction 1` (autoexec.cfg or console) before writing any
  smoothing of our own.
- ~115 fps ceiling: the engine's limiter (0x1cb3570, MaxFPS clamped 10..200) waits out the frame's
  remaining time in a loop of Sleep(1) (0x1cc8660), which overshoots by up to ~1-2 ms: a 120 cap
  (8.33 ms) lands near 9-9.5 ms, 105-115 fps. Fix: set MaxFPS 0 and cap in Ringmaster's present with
  a precise wait (sleep, then spin the last ~1 ms on the performance counter).

## Detaching body parts (19 Dec): cause found, test 78
- Ringmaster's posing matches the original's (d3d.ren 0x10034e90 / 0x10034610: parent x keyframe
  local, same two poses +0x16c/+0x178, frames +0x170/+0x17c, blend +0x184). The original mirrors
  the root in z only when model data +0xdc != 0, which is 0 for every loaded model in all snapshots
  (so ModelFlip=0 is right). Only difference: slerp vs Ringmaster's normalised lerp (negligible).
- The difference: the original draws and lights a model at position +0x40 PLUS object +0x1a0
  (0x1000f920), and the game places attachments from the same sum (client.exe 0x1cd06f0, joint
  lookup 0x1ce2d30 using the engine's own copy of the evaluator, 0x1ce2450). Ringmaster drew at
  +0x40 only. The fortune-teller snapshot has the player body (PABLO) at offset (0, -6, 0); every
  other model 0. A leaping creature likely uses the offset too. Test 78 adds it (draw, light grid,
  dynamic lights, vertex lighting). PaulloDEC to check: player waist in cutscenes, dogs mid-leap.
- Fire dogs (STUMP.ABC, 19 Dec snapshot pair): no +0x1a0 offset; the real cause is vertex-animated
  nodes (node flags 0x4). Original: decoded vertices (0x10035430; same animation = raw byte lerp,
  scale/offset then folded into the node matrix; different animations = decoded and lerped) go
  through the node's OWN matrix M(parent) x keyframe (0x10034610 tail, vertex callback 0x1000f8a0).
  Ringmaster used the parent's matrix, dropping the node's keyframe motion: d_Torso moves (0,-10,
  37..40) in attackC, so the torso stayed behind while the legs (its children) went with it.
  Test 79 uses the node's own matrix. Side effect, as the original: STUMP's torso sits 10 units
  lower than in earlier tests (its keyframes all carry y -10).

## Object-list lighting (19 Dec): test 80
- Original draw mode 2: SetupSceneView clears the world (no light grid, also for the first-person
  weapon list); every listed object goes through its type handler; lights (type 4, 0x10027410) go
  to AddDynLight (0x10027460: all but flag 0x20, at most 40). Models then use the usual formulas:
  banded A/D with D = directional add only; flag-0x8 models (all intermission pieces) per-vertex
  lights from 0x10014a90: up to 4 lights in all (grid light counts as one when a world exists),
  taken when dist^2 - R^2 < r^2 (R = object +0x68), attenuation 1 - d^2/(2r)^2, colour bytes/255.
- Intermission snapshot: white (191) light at (0,0,108) r 512, red/green/blue r 38.8 around the
  legs; with the new selection every piece gets the white light plus the coloured ones near it
  (the old 3-light cap and r + 64 test would have dropped the white on body and calves).
- Changed in play too: the flag-0x8 light test (all modes), and the first-person weapon no longer
  takes the level's light grid (the original lights it from the scene's adds only). PaulloDEC to check
  weapon brightness against vanilla.

## Frame cap and cutscene timing (19 Dec)
- Engine limiter (client.exe 0x1cb3570, end of the frame loop 0x1cb36e0): frame work timed with
  QueryPerformanceCounter, the rest of 1/MaxFPS (MaxFPS clamped 10..200) waited by Sleep(1) in a
  loop checked against timeGetTime in whole ms (0x1d1a140): each frame 1-2 ms late.
- Renderer test 81: [Display] FrameCap (0 = off): waits before SwapBuffers on a fixed schedule
  (QPC; Sleep(1) with timeBeginPeriod(1) while > 2 ms remain, then spin). Use with MaxFPS 0; the log
  line "frame cap:" shows both (engine value read through GetParameter). Launcher to expose later.
- Cutscene timing: client game time (0x1cc3db0) = timeGetTime x 0.001 + offset each frame, no
  clamp, so it can't drift. 1:19 -> 1:11 is 10% fast, which is what a 10 ms minimum frame time gives
  at ~110 fps; to look for in server.dll / object.lto (cutscenes run server-side). Not in this
  workspace: need PaulloDEC's copies.
- Cutscene timing found (server.dll 0x1002a10d): server frame delta clamped to 0.01..0.2 s and
  summed into game time, so above 100 fps game time runs fast (20% at 120). Binary patch
  binpatches/server_frame_time.md lowers the floor to 1 ms. PaulloDEC to test: intro length (1:19),
  dialogue overlap, gates/doors, drowning, physics at 120 fps.
- Launcher: cover recent settings (FrameCap, LineScale, ModelCulling, PortraitZoomOut, Decals,
  KeyFlatSprites; MaxFPS lives in default.cfg, not autoexec.cfg) and apply binpatches.
- 19 Dec, later: the server.dll patch changed nothing (intro 1:05 at 120 fps). client.exe has its own
  copy of the server (0x1d06360) with the same clamp, and that's what runs in single player:
  binpatches/client_frame_time.md. PaulloDEC: fortune teller pops and overlapping voice lines are this
  timing (correct at FrameCap 60).

## Confirmed 19 Dec (afternoon)
PaulloDEC: cutscenes smooth with the client.exe patch at FrameCap 120. Closed: blood spray hitch, cutscenes
fast above 60 fps, fortune teller animation pops, character select / intermission lighting, uneven
cutscene camera motion, mirrors and portals. Also confirmed earlier today: player torso (test 78),
fire dogs' legs (test 79), frame cap (test 81).

## Camera-facing ribbons (19 Dec, snapshots: whip, whip trail, shotgun trails): test 82, DONE (confirmed by PaulloDEC 19 Dec: trails much more visible, whip fixed; no widening option needed)
- Line-system segment flags (DrawLineSystemObject 0x100279b0): 0x1 draw as a strip (else a line),
  0x2 camera-facing (each end edge -> midpoint +- half width along normalize(cross(far mid - near
  mid, camera - near mid))), 0x4 triangle, 0x8 object space, 0x10 joined (near edge = previous
  segment's rebuilt far edge). Ringmaster ignored 0x2 and 0x10, so these strips lay flat along
  world x (the game gives each edge as two points 1-8 units apart in x) and vanished edge-on.
- Whip (SCOURGE) rope: line system with object flag 0x43, 13 segments flagged 0x13, 1 unit wide.
  Whip trail: flag 0x13, 2 wide. Shotgun trails: flag 0x3, 8 wide (~180 long) plus 1.5-wide bits.
  PaulloDEC's "thin projectile trails" are probably this; a widening option can still follow if needed.

## Poison / polygrids (19 Dec, rising-poison snapshot + vanilla screenshot): test 83, DONE with test 84 (confirmed by PaulloDEC 19 Dec: poison rises with an undulating surface)
- Large poison bodies weren't drawn at all. The poison is a container (type 9, flags 0x100: the
  invisible volume that hurts and warps the view) plus a polygrid (type 7) for the surface: at the
  poison's x/z, 4x4 points scaled (184, 0.028, 104) = 690 x 390 units, matching the volume, colour
  table entry 128 (188, 190, 188), no environment map. Ringmaster never drew polygrids.
- Test 83 draws polygrids as the original (0x1002c1f0, see world3d.c draw_polygrid): solid ones in
  the solid phase, see-through ones with the see-through world models; not in the close pass.
  Not done: the environment-map second pass (+0x160) and environment-map-only grids (flag 0x20).
- Still to check: tint/fog under the surface (game-side, cshell) once the surface shows.
- 19 Dec, test 83 feedback: surface drawn but below the poison (volume top y -61, grid -177, grid
  didn't follow the rising volume) and not animating. Cause found in cshell: the polygrid effect
  (class vtable 0x200fe140, update 0x20059a90) only runs when the grid's flags have 0x10 (or its
  +0x75 byte is set): then it copies the volume's position onto the grid (engine calls 0x268 ->
  0x26c), animates ripples (0x20059e10 / 0x20059d60) and the texture scale (0x2005a000: X/Y scale
  ping-pong between min and max over the duration; SetPolyGridTextureInfo 0x348 writes +0x164 x pan,
  +0x168 y pan, +0x16c x scale, +0x170 y scale). The original's drawer sets flag 0x20000000 on every
  polygrid it draws; Ringmaster didn't. Test 84 sets it (and logs grid flags when they change).
  Not yet found: where the engine turns 0x20000000 into 0x10 for polygrids (it does for models
  +0xc64 and sprites +0xc74, client.exe 0x1ca4730 / 0x1ca49f0). Moot: test 84 works, so the engine does convert it.
- CSoulSoup (object.lto) is a volume brush class: surface sprite sprites/world/watersoul.spr,
  SurfaceHeight, SurfaceAlpha, ShowSurface, X/YScaleMin/Max/Duration, Moveable.

## Weapon FOV, chrome fallback, launcher update (19 Dec evening): renderer test 85, launcher test 8
- [Display] WeaponFOV (0 = the view's, as the original): the close pass gets its own projection
  (horizontal degrees at 4:3, Hor+ like the view); camera unchanged. Not original behaviour.
- [Display] ChromeFallback=1: if RenderStruct +0x100 (the engine's EnvMap texture, client.exe
  0x1cbd4c0 -> 0x1d4c708) is still empty 30 frames into a level, run `EnvMap Textures\metal2.dtx`
  once through RunConsoleString (+0x1c). An original-bug fix.
- Launcher test 8: Frame-rate cap (FrameCap), Weapon field of view, Intermission portrait zoom-out
  on Display; a "Ringmaster fixes and options" group on Graphics (chrome fallback, black-keyed
  splats, back faces, line scaling, splats kept); Water ripples help updated; Check tab: a
  non-zero MaxFPS line in default.cfg is a fixable problem (MaxFPS defaults to 0, so the line is
  commented out), and the client.exe frame-time patch is checked (original / applied / unknown)
  and applied from the Check tab with a backup. 59 unit checks.

## Regular mirrors black (20 Dec, R1M1 mirror snapshot): test 86
- The mirror (textures\R1M1\ct_rdhsemirror.dtx) is on a world model (WorldData 2653ad68, BSP
  25537500) whose first polygon's surface is 0x00400108 (flag 0x8), so the model is see-through and
  drawn in phase 4 since test 69. World-model mirrors were collected only when their model was
  drawn, i.e. after draw_mirrors: the glass (left out of the normal pass) showed black, the frame
  z-fought at the rim. Portals on solid geometry were unaffected, which is why they looked fine.
- Test 86 collects see-through world models' mirrors in phase 1; drawing order unchanged.

## Launcher window rebuild (20 Dec): launcher tests 9-11, DONE (confirmed by PaulloDEC 20 Dec)

- Test 9: window layer rebuilt (no group boxes, clipped pages, ScrollWindowEx scrolling,
  keyboard focus scrolls into view); single Timing group.
- Test 10: opens centred on the monitor under the pointer, sized to its content; bottom bar
  moved in one step (no resize glitch); Check tab buttons wrap.
- Test 11: red top hat program icon (modules/launcher/icon/), DPI-matched title-bar icons.

## Parked by PaulloDEC (20 Dec 2026): do later, not now

- Graphics options in the launcher: 3D render scale / resolution, anti-aliasing
  (settings-audit.md section 10, launcher-spec.md). Texture filtering was taken off this list on
  21 Dec: renderer test 87 / launcher test 12. Parked so nothing breaks before
  the first fan release.
- **Un-parked and built 22 Dec, mostly confirmed: see the end of this file.** Fuller keyboard and mouse bindings, with a bindings editor in the launcher (research in
  findings.md, "Bindings, the mouse wheel and the controls menu"). Planned order:
  1. Wheel and side buttons: config lines via the engine's ranged `rangebind`; the proxy hands
     the wheel over one notch per press. First test: wheel bound to next / previous weapon.
  2. Fixed English key names in the input proxy, so launcher-written configs work on every
     Windows language.
  3. Launcher Controls tab editor: actions and current bindings read from autoexec.cfg; two
     bindings per action; press-to-capture (keys, five mouse buttons, wheel up / down);
     conflict warnings; reset to defaults; unit tests. Check first how the in-game menu
     shows bindings it cannot name.
  4. Optional: horizontal wheel (needs proxy-made objects).
  Controller support (XInput / SDL3 as the engine's one joystick) stays on the input
  module's plan (modules/dinput/README.md).

## Controller support and bindings editor (22 Dec): input proxy v14, launcher test 15, TO BE CONFIRMED

Built: controller as the engine's one joystick, menus and cutscenes by controller, wheel and side
buttons, Bindings tab, controller settings on the Controls tab. Details in findings.md,
"Controllers and bindings".

To confirm in the game:
- look stick: right way up, speed the same at different frame rates
- menus, cutscene skip and movies by controller
- bindings survive a new profile and a visit to the game's own controls menu

Later, if wanted:
- other non-XInput controllers (PS4 / PS5 done in test 90; PaulloDEC: those two are enough)
- horizontal wheel; rumble; button pictures instead of names

## PaulloDEC, 22 Dec
- Brightness and monitor choice (renderer test 88, launcher test 14): DONE, confirmed on the two-monitor PC.
- Native PS4 / PS5 controllers: built (proxy v15, launcher test 16, package test 90), TO BE CONFIRMED on
  USB and Bluetooth. PaulloDEC: PS4 and PS5 are enough, no PS1-PS3.
- His cfg files read correctly; profiles do hold bindings.

## PaulloDEC, 22 Dec (after test 89)
- Wheel on next / previous weapon: DONE, "worked perfectly". His files after that session keep every binding
  in both autoexec.cfg and the profile.

## Sound (22 Dec, research in findings.md; PaulloDEC has no complaints, nothing started)
1. Smoother panning: refresh playing sounds every frame or every 10-20 ms instead of 100 ms.
2. Music synth at 44.1 kHz instead of the default; read back what Windows gives; needs an A/B by ear.
3. Test only: music on the Steam Deck; `3DSoundProvider` DirectSound3D software with surround speakers.
Not recommended: replacing Miles, EAX, headphone 3D, recorded music.

## Sound fixes (22 Dec): proxy v16, launcher test 17, package test 91, TO BE CONFIRMED
Smooth panning and 44 kHz music, both switchable on the Sound tab. PaulloDEC: no further sound / music work.

## HUD and menus (built 22 Dec: renderer test 89, proxy v17, launcher test 18; waiting for PaulloDEC's test)
- Confirmed on ultrawide by PaulloDEC (test 92): HUD, menus, character select, movies, loading, alt-tab.
- Still to confirm: 4K, intermission portrait framing, target marker with auto-aim; test 93: F1 popup from the real
  edge, no blink at character select, no wrongly shaped frame after skipping the intro;
  captions and thumbnails (test 94) confirmed. Test 95: black backdrop of the crystal ball panel; nothing new or odd on
  the first-person weapon, character select and intermission (their effects are drawn now too).
- Later, if wanted: multiplayer score table without sideways stretch; cutscenes filling ultrawide.

## Level survey: DONE 22 Dec 2026 (findings.md, "Level survey")
Renderer test 97: moving level surfaces, sprite surfaces, confetti, darkening lights. Tested on a made-up level
(`modules/renderer/test/wine/world_test.c`), not yet in the game. Left:
- PaulloDEC to look at test 97: R1M3A water, R3M4A steps, R1M4A / R1M4B confetti, R4M3A lava.
- 22 Dec: PaulloDEC saw no new problems with test 98; the intro's sky mirror (Starbearer) and the first level's end mirror are right.
- mirrors: done in test 98 (findings.md, "Mirrors: reflection or sky"). PaulloDEC to check a level-end mirror (R1M1B), the intro's
  tent, a rotating one (R2M2C), and that no wall or door is missing now that level surfaces are one-sided;
- lights on doors and platforms, shadows from dynamic lights (CastShadows).

## Resolution, supersampling, antialiasing (research done 22 Dec 2026)
docs/resolution-plan.md. Part A (3D resolution, crisp pixels, display scaling): renderer test 100, confirmed by PaulloDEC.
Part B (antialiasing, default 2x, with cut-out textures): renderer test 101, confirmed by PaulloDEC ("Looking great").
Test 102 (character select below 100%, heads in mirrors): confirmed by PaulloDEC.
Test 103 (smooth turning of characters; `PictureShape` 16:9 / 16:10 / 4:3 with bars): works; test 104 (even turning speed, ball cut off at the bars): confirmed by PaulloDEC.
Fences drawn under what is behind them: fixed in test 106, confirmed by PaulloDEC (22 Dec).
Lightning to the middle of the level: fixed in proxy v23, confirmed by PaulloDEC (23 Dec).
Steam Deck: controller works; playable with the music off (PaulloDEC). Proxy v24 leaves the music out there by itself, HUD and launcher (font, outlines, scroll bars) fixed: confirmed by PaulloDEC (23 Dec).
  Music on the Deck: our own player, proxy v25 (docs/music-plan.md). PaulloDEC on Windows with it: seemed fine. First comparison (2 pieces) done, player corrected in proxy v26. Full run of all 46 done, level corrected in v27; Deck: music plays (PaulloDEC, 23 Dec). Settled unless PaulloDEC hears something. No release before this is settled (PaulloDEC).
First public release will be 0.9 (PaulloDEC, 22 Dec).
Installer (docs/installer.md): built 22 Dec, waiting for PaulloDEC's test on real Windows. Next: GitHub release, public README, hide test-only options.
Test 105 (old decals after loading a save in the same level): confirmed by PaulloDEC (23 Dec).
- Rare hang at the start (2 of about 45 automated starts): dinput_proxy.log now says where (`[watch]` lines, watchdog.c). Look there if anyone reports a freeze.

## 23 Dec, build 76 (renderer test 110, proxy v28, launcher test 29), confirmed by PaulloDEC
- Sky losing its fog in cutscenes (Beastmaster intro): fixed. Colour steps in dark fog: dithering. Our music player is the default on Windows too. (findings.md, end)

## Launcher clean-up (23 Dec): build 77 (launcher test 30, renderer test 111), waiting for PaulloDEC
Options sorted with PaulloDEC (his sheet "Ringmaster launcher options"): 32 core, 47 advanced (shown with "Show advanced options", in their places), 21 on the Testing tab (`-testing` only).
- Removed, from the renderer too: Invert camera rotation, Mirror models, Mirror weapon (PaulloDEC: a left-handed look isn't needed), Opaque sky.
- Movies -> "Skip intro movies" (ticked = skip). Damage bars -> a list: all / all but the horde / bosses only / none. Window size greyed out in fullscreen.

## Crosshairs (23 Dec): build 78 (proxy v29, launcher test 31): ours confirmed by PaulloDEC (23 Dec)
Triangle (the game's own, never offered) and six of ours: Chevron, Circle, Corners, Cross, Dot, T-shape. A folder in interface\crosshairs with a neutral.pcx is a crosshair (readme.txt there). Possible later: a picture of the choice in the launcher.

## 26 Dec, builds 80 and 81 (renderer tests 112, 113)
- Black sky in Waste Wharf 1's fog, and whole purple windows drawn broken: fixed, confirmed by PaulloDEC (26 Dec).

## 26 Dec, build 82 (renderer test 114, proxy v31), confirmed by PaulloDEC
- Dark lens flares in Waste Wharf 1; far flames in fog are white now, as in the original.
- The mirror's frame in the Celestial's fortune teller scene is fogged.
- Tooltip text in the menus: letters no longer run together.

## 26 Dec, smoothness (findings.md, end)
- Launcher test 32: the Frame-rate cap's tooltip tells G-Sync/FreeSync users to stay a few frames below the maximum. In build 83.
- Decided by PaulloDEC: no new way of presenting frames (DXGI) for now, nothing risky in the rendering; no automatic cap.
- Build 83, renderer test 115, TO BE CONFIRMED: the window is cleared late (`[Display] LateClear`, default 1; launcher: Display, "Reduce black flashes", advanced). For the black flashes with NVIDIA's layered method (findings.md).
  PaulloDEC played a whole level without any, before this change, with no other windows open: what sets them off is unknown. If it helps, Invaluable could have the same.

## 27 Dec, build 84 (renderer test 116), TO BE CONFIRMED by PaulloDEC
- R2M2, end-of-level mirror: an empty frame until alt-tab. R2M2, a broken picture in front of a glass case. Both redrawn from his snapshots before and after (findings.md, end).

## 28 Dec, build 85 (renderer test 117, launcher test 33), TO BE CONFIRMED by PaulloDEC
- Less work a frame (findings.md, end). To repeat: the busy fights of 28 Dec, layered, cap 117, capture and log; the log's "3D parts" line says what is left. To look at: edges of the picture when turning, water, cutscenes, character select, intermission, turning mirrors.
- Switch: `[Debug] ViewCulling`, launcher Testing tab.

## 28 Dec, after build 85
- Build 85's speed-up confirmed by PaulloDEC's second capture; nothing missing at the edges of the picture. Still to be looked at: water, cutscenes, character select, intermission, turning mirrors.
- **For build 86** (proxy v32, committed, not sent): the game's crash on quitting (findings.md, end). Not worth a build alone.

## 29 Dec, build 86 (renderer test 118, proxy v32, launcher test 34): release candidate of 0.9
- Logs, because players post them: `ringmaster_ren.log` no longer names the title of the window in front (only its class), and both logs leave out the user's name in `C:\Users\...` (`modules/logname.h`).
- The launcher's title is the release's version from the pack ("Ringmaster 0.9"); with `-testing` also the build and the test number.
- `ringmaster_licences.txt` goes in the game folder (made by tools/make_release.py from the three licence files); "Remove Ringmaster" takes it away.
- The crash on quitting (proxy v32) is in.
- **Build 86 must not be released**: it crashes at the first lightning bolt between two objects (findings.md, end). **Build 87** (proxy v33) is the release candidate.
- PaulloDEC: build 87 replayed where 86 crashed: no crash. Fresh 1.0 install and "Remove Ringmaster" on a Windows 10 PC: fine. VirusTotal on 87: 3 of 70 (Microsoft's Wacatac.C!ml, a machine-learning guess; no Defender warning on his four PCs).

## 30 Dec, build 88 (renderer test 119): release candidate of 0.9
- The whip's rope takes the light of its handle; the roof ornament in Waste Wharf 1 lost its black square (findings.md, end).
- **The repository is public and v0.9 is released with build 87** (29 Dec). Downloaded from there on two Windows 11 PCs: no complaint from Defender. The whip and the ornament of build 88: PaulloDEC says good.

## 30 Dec, build 89 = version 0.9.1 (proxy v34, renderer test 119)
- Lens flares behind a wall no longer show through it (findings.md, end). Also has what 88 had. Released versions get a number of their own from here on.
- v0.9.1 released 30 Dec.

## 31 Dec, build 90 = version 0.9.2 (renderer test 120)
- Enemies meant to be invisible wear the game's invisibility texture (findings.md, end). To confirm in the game: R3M2A, and that lens flares through walls are gone.

## 1 Jan 2027, build 91 = version 0.9.2, in place of build 90 (proxy v35, renderer test 121)
- The dark bar in Midway 1's sky and the wildly spinning spawner top (findings.md, end). To confirm in the game: Midway 1's start; and a log with "[game] spawner tops spinning wildly after loading: fixed" once a level is loaded.
- No level files in the workspace, so neither was played here: the sky was redrawn from a snapshot, the spawner run with the game's own code.

## 1 Jan 2027, build 92 = version 0.9.2, in place of build 91 (proxy v36, renderer test 122)
- Blood in the air without black cards; more about a bad exit in the logs (findings.md, end). To confirm in the game: the Celestial's last boss. Open: the 9 second exit; needs both logs if it comes back.
- PaulloDEC, 1 Jan: the sky of Midway 1 is right. His log also shows the spawner fix going in when a level loads.

## 1 Jan 2027, build 93 = version 0.9.2, in place of build 92 (proxy v37, renderer test 123)
- The stop while quitting (findings.md, end). If a log has "an object taken away twice", look up the address after "asked by" and find the real cause.

## 2 Jan 2027, build 94 = version 0.9.2, in place of build 93 (proxy v38, renderer test 124, launcher test 35)
- The game's own option pages agree with the launcher (findings.md, end). To confirm in the game: how the new labels fit in the real font; Draw Mirrors off and on in a level; the wheel on the Mouse page; 3D Sound settings.
