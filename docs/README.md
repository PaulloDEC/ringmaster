# Docs

- `findings.md`: everything known about the game's internals, with addresses.
- The project plan (goals, workstreams, roadmap, decisions) is kept as a Claude Doc: https://claude.ai/artifact/LHYdeCviQccTbkd3XQmd46

- [psychofixer-map.md](psychofixer-map.md): how the community widescreen fix works, and Ringmaster's own design for widescreen.
- [renderer-interface.md](renderer-interface.md): the engine/renderer contract (d3d.ren), first pass, for our own renderer.
- [world-data.md](world-data.md): the level, polygon, surface and texture structures the renderer receives.
- [render-state-map.md](render-state-map.md): every render state the original renderer's frame passes set or inherit (from the decompilation), and the water conclusion.
- `decomp/d3d/`: decompiled excerpts of the original renderer's frame path (reference only); tooling in `tools/ghidra/`.
