#!/usr/bin/env python3
"""
patch_bundler.py - Snapshot, diff, bundle, and apply master game patches.
Uses only the Python 3 standard library.
"""

import argparse
import hashlib
import json
import os
import shutil
import sys
import zipfile
from pathlib import Path

CHUNK_SIZE = 1024 * 1024  # 1 MB


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        while chunk := f.read(CHUNK_SIZE):
            h.update(chunk)
    return h.hexdigest()


def scan_directory(root: Path) -> dict[str, dict[str, str]]:
    """
    Recursively hashes all files under `root`.
    Keys are lowercased POSIX relative paths so Windows case-only renames
    (e.g. GAME.EXE -> game.exe) are matched as the same file.
    """
    entries: dict[str, dict[str, str]] = {}
    root = root.resolve()
    file_count = 0

    for dirpath, _, filenames in os.walk(root):
        for filename in filenames:
            full_path = Path(dirpath) / filename
            if full_path.is_symlink():
                continue
            rel_posix = full_path.relative_to(root).as_posix()
            key = rel_posix.lower()
            entries[key] = {
                "path": rel_posix,
                "sha256": sha256_file(full_path),
            }
            file_count += 1
            if file_count % 250 == 0:
                print(f"  Scanned {file_count} files...", end="\r", flush=True)

    print(f"  Scanned {file_count} files.   ")
    return entries


def safe_resolve(base: Path, rel_posix: str) -> Path:
    """Prevents zip-slip path traversal outside the target game directory."""
    target = (base / Path(rel_posix)).resolve()
    try:
        target.relative_to(base.resolve())
    except ValueError as exc:
        raise ValueError(f"Unsafe path in patch archive: {rel_posix}") from exc
    return target


def cmd_snapshot(args: argparse.Namespace) -> None:
    game_dir = Path(args.game_dir)
    if not game_dir.is_dir():
        sys.exit(f"Error: '{game_dir}' is not a valid directory.")

    print(f"Taking snapshot of: {game_dir.resolve()}")
    files = scan_directory(game_dir)

    out_path = Path(args.manifest)
    out_path.write_text(json.dumps(files, indent=2), encoding="utf-8")
    print(f"Snapshot saved to: {out_path}")


def cmd_build(args: argparse.Namespace) -> None:
    game_dir = Path(args.game_dir).resolve()
    manifest_path = Path(args.manifest)
    output_zip = Path(args.output)

    if not game_dir.is_dir():
        sys.exit(f"Error: '{game_dir}' is not a valid directory.")
    if not manifest_path.is_file():
        sys.exit(f"Error: snapshot file '{manifest_path}' not found.")

    before: dict[str, dict[str, str]] = json.loads(
        manifest_path.read_text(encoding="utf-8")
    )

    print(f"Scanning patched folder: {game_dir}")
    after = scan_directory(game_dir)

    added = [after[k] for k in sorted(after.keys() - before.keys())]
    modified = [
        after[k]
        for k in sorted(after.keys() & before.keys())
        if after[k]["sha256"] != before[k]["sha256"]
    ]
    deleted = [before[k]["path"] for k in sorted(before.keys() - after.keys())]

    if not added and not modified and not deleted:
        print("No changes detected between snapshot and current folder.")
        return

    patch_manifest = {
        "version": 1,
        "added": added,
        "modified": modified,
        "deleted": deleted,
    }

    print(f"Building master patch: {output_zip}")
    with zipfile.ZipFile(
        output_zip, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=6
    ) as zf:
        zf.writestr("patch_manifest.json", json.dumps(patch_manifest, indent=2))
        for entry in added + modified:
            rel_path = entry["path"]
            src = game_dir / Path(rel_path)
            zf.write(src, arcname=f"files/{rel_path}")

    size_mb = output_zip.stat().st_size / (1024 * 1024)
    print("\nMaster patch created successfully:")
    print(f"  Added:    {len(added)} file(s)")
    print(f"  Modified: {len(modified)} file(s)")
    print(f"  Deleted:  {len(deleted)} file(s)")
    print(f"  Archive:  {output_zip} ({size_mb:.2f} MB)")


def cmd_apply(args: argparse.Namespace) -> None:
    patch_zip = Path(args.patch)
    game_dir = Path(args.game_dir).resolve()

    if not patch_zip.is_file():
        sys.exit(f"Error: patch archive '{patch_zip}' not found.")
    if not game_dir.is_dir():
        sys.exit(f"Error: '{game_dir}' is not a valid directory.")

    with zipfile.ZipFile(patch_zip, "r") as zf:
        if "patch_manifest.json" not in zf.namelist():
            sys.exit("Error: archive does not contain a patch_manifest.json.")

        manifest = json.loads(zf.read("patch_manifest.json").decode("utf-8"))
        to_write = manifest.get("added", []) + manifest.get("modified", [])
        to_delete = manifest.get("deleted", [])

        if args.dry_run:
            print("[DRY RUN] No files will be modified.\n")
            for entry in manifest.get("added", []):
                print(f"  + ADD:    {entry['path']}")
            for entry in manifest.get("modified", []):
                print(f"  ~ UPDATE: {entry['path']}")
            for rel_path in to_delete:
                print(f"  - DELETE: {rel_path}")
            return

        print(f"Applying patch to: {game_dir}")
        for entry in to_write:
            rel_path = entry["path"]
            expected_hash = entry["sha256"]
            target = safe_resolve(game_dir, rel_path)
            target.parent.mkdir(parents=True, exist_ok=True)

            with zf.open(f"files/{rel_path}") as src, target.open("wb") as dst:
                shutil.copyfileobj(src, dst, length=CHUNK_SIZE)

            actual_hash = sha256_file(target)
            if actual_hash != expected_hash:
                sys.exit(f"Error: SHA-256 mismatch after writing '{rel_path}'!")

        removed_count = 0
        for rel_path in to_delete:
            target = safe_resolve(game_dir, rel_path)
            if target.is_file():
                target.unlink()
                removed_count += 1

    print("\nPatch applied and verified:")
    print(f"  Written: {len(to_write)} file(s)")
    print(f"  Deleted: {removed_count} file(s)")


def main() -> None:
    parser = argparse.ArgumentParser(
        description="Bundle multiple game patches into a single verifiable master patch."
    )
    sub = parser.add_subparsers(dest="command", required=True)

    p_snap = sub.add_parser("snapshot", help="Scan a clean game folder before patching.")
    p_snap.add_argument("game_dir", help="Path to the clean game installation folder.")
    p_snap.add_argument("manifest", help="Output JSON snapshot file (e.g. before.json).")
    p_snap.set_defaults(func=cmd_snapshot)

    p_build = sub.add_parser("build", help="Diff against snapshot and create master patch zip.")
    p_build.add_argument("game_dir", help="Path to the fully patched game folder.")
    p_build.add_argument("manifest", help="The before-patching JSON snapshot file.")
    p_build.add_argument("output", help="Output master patch zip (e.g. master_patch.zip).")
    p_build.set_defaults(func=cmd_build)

    p_apply = sub.add_parser("apply", help="Apply a master patch zip to a clean game folder.")
    p_apply.add_argument("patch", help="Path to the master patch zip.")
    p_apply.add_argument("game_dir", help="Path to the target game folder.")
    p_apply.add_argument("--dry-run", action="store_true", help="Preview changes without modifying files.")
    p_apply.set_defaults(func=cmd_apply)

    args = parser.parse_args()
    args.func(args)


if __name__ == "__main__":
    main()