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

SRC := dinput_proxy.c device_proxy.c coalesce.c rawmouse.c rawdecode.c screenfix.c pixconv.c precisetime.c \
       wheel.c padlogic.c pad.c padsrc.c dspad.c joydev.c gamefix.c uiscale.c
OUT := build

all: $(OUT)/dinput.dll

$(OUT)/dinput.dll: $(SRC) dinput.def proxy.h coalesce.h rawmouse.h screenfix.h pixconv.h precisetime.h wheel.h padlogic.h pad.h padsrc.h dspad.h joydev.h gamefix.h uiscale.h keynames.h dinput_proxy.ini | $(OUT)
	$(CROSS) $(CFLAGS) $(LDFLAGS) -o $@ $(SRC) dinput.def $(LIBS)
	cp dinput_proxy.ini $(OUT)/

$(OUT):
	mkdir -p $(OUT)

test: | $(OUT)
	$(HOSTCC) -O1 -Wall -Wextra -fsanitize=address,undefined -o $(OUT)/test_coalesce test/test_coalesce.c coalesce.c
	$(HOSTCC) -O1 -Wall -Wextra -fsanitize=address,undefined -o $(OUT)/test_rawdecode test/test_rawdecode.c rawdecode.c
	$(HOSTCC) -O1 -Wall -Wextra -fsanitize=address,undefined -o $(OUT)/test_pixconv test/test_pixconv.c pixconv.c
	$(HOSTCC) -O1 -Wall -Wextra -fsanitize=address,undefined -o $(OUT)/test_wheel test/test_wheel.c wheel.c
	$(HOSTCC) -O1 -Wall -Wextra -fsanitize=address,undefined -o $(OUT)/test_padlogic test/test_padlogic.c padlogic.c -lm
	$(HOSTCC) -O1 -Wall -Wextra -fsanitize=address,undefined -o $(OUT)/test_dspad test/test_dspad.c dspad.c padlogic.c -lm
	$(OUT)/test_dspad
	$(OUT)/test_wheel
	$(OUT)/test_padlogic
	$(OUT)/test_coalesce
	$(OUT)/test_rawdecode
	$(OUT)/test_pixconv

clean:
	rm -rf $(OUT)

.PHONY: all test clean
