#!/bin/sh
# Build every Ringmaster module and zip ALL runtime files together, with a VERSIONS.txt,
# so a test package never leaves an older component behind.
# Usage: tools/make_package.sh <output.zip>
set -e
out="$1"; [ -n "$out" ] || { echo "usage: $0 output.zip"; exit 1; }
root=$(cd "$(dirname "$0")/.." && pwd)
make -s -C "$root/modules/renderer"
make -s -C "$root/modules/dinput"
tmp=$(mktemp -d)
cp "$root/modules/renderer/build/d3d.ren" "$root/modules/renderer/ringmaster_ren.ini" "$tmp/"
cp "$root/modules/dinput/build/dinput.dll" "$root/modules/dinput/build/dinput_proxy.ini" "$tmp/"
ren=$(grep -o 'REN_VERSION "[^"]*"' "$root/modules/renderer/ren_main.c" | cut -d'"' -f2)
px=$(grep -o 'kpc_dinput proxy v[0-9]*' "$root/modules/dinput/dinput_proxy.c" | head -1)
{
  echo "Ringmaster test package"
  echo "Built from commit $(git -C "$root" rev-parse --short HEAD) on $(date -u +%Y-%m-%d)"
  echo
  echo "d3d.ren            $ren"
  echo "ringmaster_ren.ini renderer settings (defaults)"
  echo "dinput.dll         $px"
  echo "dinput_proxy.ini   input proxy settings (defaults)"
  echo
  echo "Copy all four into the game folder (next to CLIENT.EXE), replacing the old ones."
  echo "If you've changed settings in either .ini, copy those changes across."
} > "$tmp/VERSIONS.txt"
rm -f "$out"
(cd "$tmp" && zip -q "$out" d3d.ren ringmaster_ren.ini dinput.dll dinput_proxy.ini VERSIONS.txt)
rm -rf "$tmp"
echo "packaged: $out"
