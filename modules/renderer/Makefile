# Ringmaster renderer: d3d.ren replacement (32-bit, MinGW, OpenGL)
#
#   make          build build/d3d.ren
#   make test     build and run the unit tests natively
#   make clean

CROSS   ?= i686-w64-mingw32-gcc
HOSTCC  ?= gcc
CFLAGS  := -O2 -Wall -Wextra -std=gnu11
LDFLAGS := -shared -static-libgcc -s
LIBS    := -lopengl32 -lgdi32 -luser32 -lwinmm

SRC := ren_main.c blit16.c fakedd.c world3d.c perfmon.c ui.c thumb.c offscreen.c
OUT := build

all: $(OUT)/d3d.ren

$(OUT)/d3d.ren: $(SRC) blit16.h fakedd.h world3d.h ui.h thumb.h offscreen.h res3d.h rmgl.h glstate.h perfmon.h | $(OUT)
	$(CROSS) $(CFLAGS) $(LDFLAGS) -o $@ $(SRC) $(LIBS)

$(OUT):
	mkdir -p $(OUT)

test: | $(OUT)
	$(HOSTCC) -O1 -Wall -Wextra -fsanitize=address,undefined -o $(OUT)/test_blit16 test/test_blit16.c blit16.c
	$(OUT)/test_blit16
	$(HOSTCC) -O1 -Wall -Wextra -fsanitize=address,undefined -o $(OUT)/test_ui test/test_ui.c ui.c -lm
	$(OUT)/test_ui
	$(HOSTCC) -O1 -Wall -Wextra -fsanitize=address,undefined -o $(OUT)/test_thumb test/test_thumb.c thumb.c -lm
	$(OUT)/test_thumb

clean:
	rm -rf $(OUT)

.PHONY: all test clean
