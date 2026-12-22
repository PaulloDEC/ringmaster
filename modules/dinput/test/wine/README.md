# Wine harness

Runs the real proxy code (64-bit, or 32-bit with `ARCH=i686` and wine32 installed) against a copy of the way the engine binds and reads
devices, with a stand-in XInput (`fakexi.c`) and a stand-in cshell.dll (`cs.c`). Not part of
`make test`: it needs Wine, Python 3 and a display.

`padsrc_test.c` does the same for controller reading, with a pipe as the PlayStation one.

`run.sh <empty folder>` builds and runs it. The first lines list the devices; every check prints
PASS or FAIL.

`wideui_test.c` checks menus and HUD on wide screens with the real `d3d.ren` and cshell.dll (32-bit, needs Mesa's
32-bit OpenGL and a window manager; how to build it is in its header).
