CC := i686-w64-mingw32-gcc
music_compare.exe: main.c analyse.c analyse.h ../../modules/music/dmusic.c ../../modules/music/player.c ../../modules/music/musicfile.c
	$(CC:gcc=windres) -I ../../modules/music ../../modules/music/music.rc -O coff -o build/music.o
	$(CC) -O2 -DSELFTEST -Wall -Wno-misleading-indentation -Wno-unused-function -std=gnu11 -static-libgcc -s -o build/$@ main.c analyse.c ../../modules/music/musicfile.c build/music.o -lole32 -luuid -lwinmm -ldxguid -ldsound
