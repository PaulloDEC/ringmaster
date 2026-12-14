# Ringmaster input module: dinput.dll (32-bit, MinGW)
#
#   make          build dinput.dll
#   make test     build and run the unit tests natively
#   make clean

CROSS   ?= i686-w64-mingw32-gcc
HOSTCC  ?= gcc
CFLAGS  := -O2 -Wall -Wextra -std=gnu11
LDFLAGS := -shared -static-libgcc -s -Wl,--enable-stdcall-fixup
LIBS    := -luser32

SRC := dinput_proxy.c device_proxy.c coalesce.c rawmouse.c rawdecode.c screenfix.c pixconv.c precisetime.c
OUT := build

all: $(OUT)/dinput.dll

$(OUT)/dinput.dll: $(SRC) dinput.def proxy.h coalesce.h rawmouse.h screenfix.h pixconv.h precisetime.h | $(OUT)
	$(CROSS) $(CFLAGS) $(LDFLAGS) -o $@ $(SRC) dinput.def $(LIBS)
	cp dinput_proxy.ini $(OUT)/

$(OUT):
	mkdir -p $(OUT)

test: | $(OUT)
	$(HOSTCC) -O1 -Wall -Wextra -fsanitize=address,undefined -o $(OUT)/test_coalesce test/test_coalesce.c coalesce.c
	$(HOSTCC) -O1 -Wall -Wextra -fsanitize=address,undefined -o $(OUT)/test_rawdecode test/test_rawdecode.c rawdecode.c
	$(HOSTCC) -O1 -Wall -Wextra -fsanitize=address,undefined -o $(OUT)/test_pixconv test/test_pixconv.c pixconv.c
	$(OUT)/test_coalesce
	$(OUT)/test_rawdecode
	$(OUT)/test_pixconv

clean:
	rm -rf $(OUT)

.PHONY: all test clean
