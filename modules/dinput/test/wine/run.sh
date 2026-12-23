#!/bin/sh
# usage: [ARCH=i686] run.sh <work folder>   (needs mingw-w64, wine and a DISPLAY; ARCH=i686 needs wine32)
set -e
here=$(cd "$(dirname "$0")" && pwd); src=$(cd "$here/../.." && pwd)
mkdir -p "$1"; cd "$1"
CC=${ARCH:-x86_64}-w64-mingw32-gcc
$CC -shared -O1 -static-libgcc -Wl,--kill-at -o xinput1_4.dll "$here/fakexi.c"
# the proxy only trusts a game DLL with 1.13's time stamp and image size: give the stand-in those
$CC -shared -nostdlib -O1 -s -Wl,-e,0 -Wl,--kill-at -o tmpcs01.dll "$here/cs.c"
python3 -c "
import struct
d = bytearray(open('tmpcs01.dll', 'rb').read()); o = struct.unpack_from('<I', d, 0x3c)[0]
struct.pack_into('<I', d, o + 8, 0x3A8486D3); struct.pack_into('<I', d, o + 80, 0x1EB000)
open('tmpcs01.dll', 'wb').write(d)"
$CC -O1 -static-libgcc -I"$src" -o h.exe "$here/engine_harness.c" "$here/stub.c" "$src/dinput_proxy.c" "$src/device_proxy.c" \
    "$src/coalesce.c" "$src/rawmouse.c" "$src/rawdecode.c" "$src/precisetime.c" "$src/wheel.c" "$src/padlogic.c" \
    "$src/pad.c" "$src/padsrc.c" "$src/dspad.c" "$src/joydev.c" "$src/gamefix.c" "$src/uiscale.c" "$src/watchdog.c" \
    "$src/../music/dmusic.c" "$src/../music/player.c" "$src/../music/musicfile.c" -lwinmm -luser32
[ -f dinput_proxy.ini ] || cp "$src/dinput_proxy.ini" .
$CC -O1 -static-libgcc -DPADSRC_TEST -I"$src" -o p.exe "$here/padsrc_test.c" "$src/padsrc.c" "$src/dspad.c" -luser32
run() { env -i HOME="$HOME" PATH=/usr/bin:/bin DISPLAY="$DISPLAY" WINEPREFIX="${WINEPREFIX:-$HOME/.wine}" WINEDEBUG=-all WINEDLLOVERRIDES=xinput1_4=n wine "$1"; }
run p.exe
run h.exe
