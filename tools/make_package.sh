#!/bin/sh
# Build every Ringmaster module and zip ALL runtime files together, with a VERSIONS.txt,
# so a test package never leaves an older component behind.
# Usage: tools/make_package.sh <output.zip>
set -e
out="$1"; [ -n "$out" ] || { echo "usage: $0 output.zip"; exit 1; }
root=$(cd "$(dirname "$0")/.." && pwd)
make -s -C "$root/modules/renderer"
make -s -C "$root/modules/dinput"
make -s -C "$root/modules/launcher"
tmp=$(mktemp -d)
cp "$root/modules/renderer/build/d3d.ren" "$root/modules/renderer/ringmaster_ren.ini" "$tmp/"
cp "$root/modules/dinput/build/dinput.dll" "$root/modules/dinput/build/dinput_proxy.ini" "$tmp/"
cp "$root/modules/launcher/build/Ringmaster.exe" "$tmp/"
ren=$(grep -o 'REN_VERSION "[^"]*"' "$root/modules/renderer/ren_main.c" | cut -d'"' -f2)
la=$(grep -o 'RM_LAUNCHER_VERSION "[^"]*"' "$root/modules/launcher/launcher.c" | cut -d'"' -f2)
px=$(grep -o 'kpc_dinput proxy v[0-9]*' "$root/modules/dinput/dinput_proxy.c" | head -1)
{
  echo "Ringmaster test package"
  echo "Built from commit $(git -C "$root" rev-parse --short HEAD) on $(date -u +%Y-%m-%d)"
  echo
  echo "d3d.ren            $ren"
  echo "ringmaster_ren.ini renderer settings (defaults)"
  echo "dinput.dll         $px"
  echo "dinput_proxy.ini   input proxy settings (defaults)"
  echo "Ringmaster.exe     $la"
  echo
  echo "Copy the three program files into the game folder (next to CLIENT.EXE), replacing the old ones."
  echo "The two .ini files hold the defaults: copy them only if the game folder has none yet"
  echo "(Ringmaster.exe edits your existing ones, and its Check tab shows anything that differs)."
} > "$tmp/VERSIONS.txt"
rm -f "$out"
(cd "$tmp" && zip -q "$out" d3d.ren ringmaster_ren.ini dinput.dll dinput_proxy.ini Ringmaster.exe VERSIONS.txt)
rm -rf "$tmp"
echo "packaged: $out"
