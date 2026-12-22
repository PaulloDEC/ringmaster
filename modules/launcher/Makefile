# Ringmaster launcher: Ringmaster.exe (32-bit, MinGW, Windows API only)
#
#   make          build build/Ringmaster.exe
#   make clean

CROSS   ?= i686-w64-mingw32-gcc
WINDRES ?= i686-w64-mingw32-windres
CFLAGS  := -O2 -Wall -Wextra -std=gnu11
LDFLAGS := -mwindows -static-libgcc -s
LIBS    := -lcomctl32 -lshell32 -lgdi32 -luser32 -lole32 -luuid -ladvapi32
OUT     := build

all: $(OUT)/Ringmaster.exe

$(OUT)/res.o: ringmaster.rc ringmaster.manifest icon/ringmaster.ico art/banner.bmp font/selawik.ttf font/selawik-bold.ttf | $(OUT)
	$(WINDRES) ringmaster.rc -O coff -o $@

SRC := launcher.c setup.c install.c unpack.c settings.c bindings.c ../dinput/padlogic.c ../dinput/padsrc.c ../dinput/dspad.c
$(OUT)/Ringmaster.exe: $(SRC) ../renderer/res3d.h settings.h bindings.h textfile.h setup.h install.h unpack.h ../dinput/padlogic.h ../dinput/padsrc.h ../dinput/dspad.h ../dinput/keynames.h $(OUT)/res.o | $(OUT)
	$(CROSS) $(CFLAGS) $(LDFLAGS) -o $@ $(SRC) $(OUT)/res.o $(LIBS)

$(OUT):
	mkdir -p $(OUT)

# native unit tests of the file handling (settings.c), on copies of test/data
HOSTCC ?= gcc
test: | $(OUT)
	$(HOSTCC) -O1 -g -Wall -Wextra -fsanitize=address,undefined -o $(OUT)/test_unpack test/test_unpack.c unpack.c
	python3 test/test_unpack.py launcher.c | ./$(OUT)/test_unpack
	$(HOSTCC) -O1 -g -Wall -Wextra -Wno-format-truncation -std=gnu11 -o $(OUT)/test_settings test/test_settings.c settings.c bindings.c ../dinput/padlogic.c -lm
	$(HOSTCC) -O1 -g -Wall -Wextra -Wno-format-truncation -std=gnu11 -fsanitize=address,undefined -o $(OUT)/test_bindings test/test_bindings.c settings.c bindings.c ../dinput/padlogic.c -lm
	ASAN_OPTIONS=detect_leaks=0 ./$(OUT)/test_bindings $(OUT)/bindgame
	cp ../renderer/build/d3d.ren ../dinput/build/dinput.dll $(OUT)/ 2>/dev/null || true
	./$(OUT)/test_settings $(TESTDATA) $(OUT)/testgame

TESTDATA ?= test/data

clean:
	rm -rf $(OUT)

.PHONY: all clean test
