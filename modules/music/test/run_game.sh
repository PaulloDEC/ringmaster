#!/bin/sh
# builds a dinput.dll that plays the game's playlist by itself once the menu music is on: run_game.sh <out.dll>, then start the game with it
cd "$(dirname "$0")/../../dinput" && make >/dev/null && i686-w64-mingw32-gcc -O2 -w -std=gnu11 -shared -static-libgcc -s -Wl,--enable-stdcall-fixup -o "$1" $(make -pn | sed -n 's/^SRC := //p') ../music/test/drive_game.c build/music.o dinput.def -luser32 -lwinmm
