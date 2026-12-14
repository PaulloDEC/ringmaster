# Binary patches

Small, verified changes to game files, for bugs that can't be fixed from a replacement module. Each patch is one file describing:

- the target file and its expected hash (US 1.13),
- each change: file offset, original bytes, new bytes,
- why the change is needed, with a link to the relevant notes in `docs/`.

The patcher refuses to apply a patch unless the original bytes match exactly. None exist yet.
