# Ghidra reference tooling

Used to decompile the original renderer (US 1.13 `d3d.ren`) as reference for
`docs/render-state-map.md`. Nothing here is built into Ringmaster; the game binaries stay outside
the repository.

Setup (as in the 19 Dec 2026 session): Ghidra 12.2 (needs JDK 25), then

```sh
export GHIDRA=/path/to/ghidra_12.2_PUBLIC GHPROJ=$HOME/ghproj
mkdir -p $GHPROJ
$GHIDRA/support/analyzeHeadless $GHPROJ kpc -import /path/to/d3d.ren -loader PeLoader
./gh.sh ApplyNames.java $PWD/names.tsv $PWD/cvars.tsv $PWD/d3d6.h   # once
./gh.sh Decomp.java /tmp/decomp ALL                                   # one .c per function
python3 trace_states.py /tmp/decomp DrawScenePasses 3                 # state calls in order
python3 state_table.py /tmp/decomp RenderSceneBody                    # writes per function
```

- `names.tsv`: known function and data names (sources: docs/findings.md, docs/world-data.md,
  docs/renderer-interface.md, and the 19 Dec reading). Add to it as things are identified.
- `cvars.tsv`: the renderer's console-variable table (0x100443d0..0x10044c54), extracted from the
  binary; `ApplyNames` labels each variable `cv_<Name>`.
- `d3d6.h`: Direct3D 6 enums and the IDirect3DDevice3 vtable, so device calls decompile with names.
- For client.exe: `PROG=client.exe ./gh.sh Decomp.java /tmp/decomp_client ALL` after importing it.
