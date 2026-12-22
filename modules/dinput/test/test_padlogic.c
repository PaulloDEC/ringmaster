#include "../padlogic.h"
#include <stdio.h>
#include <string.h>
#include <math.h>
static int fails;
#define CHECK(c, m) do { int ok_ = (c); printf("%-66s %s\n", m, ok_ ? "PASS" : "FAIL"); if (!ok_) fails++; } while (0)
#define B PBIT
int main(void)
{
    pad_cfg c; pad_cfg_defaults(&c);
    pad_raw r; memset(&r, 0, sizeof r);
    CHECK(pad_buttons(&c, &r, 0) == 0, "at rest: nothing");
    r.lx = 3000; r.ly = -2500; r.rx = 2000;
    float x, y; pad_look(&c, &r, &x, &y);
    CHECK(pad_buttons(&c, &r, 0) == 0 && x == 0 && y == 0, "stick drift inside the dead zone: nothing");
    memset(&r, 0, sizeof r); r.buttons = 0x1000 | 0x0008 | 0x0200;
    CHECK(pad_buttons(&c, &r, 0) == (B(PB_A) | B(PB_DRIGHT) | B(PB_RB)), "A, D-pad right, RB");
    memset(&r, 0, sizeof r); r.ly = 32767;
    CHECK(pad_buttons(&c, &r, 0) == B(PB_LUP), "full forward: Up only, no gentle tilt");
    r.ly = 14000;
    CHECK(pad_buttons(&c, &r, 0) == (B(PB_LUP) | B(PB_LTILT)), "half forward: Up + gentle tilt");
    r.lx = 23170; r.ly = 23170;
    CHECK(pad_buttons(&c, &r, 0) == (B(PB_LUP) | B(PB_LRIGHT)), "diagonal: Up + Right");
    r.lx = 5000; r.ly = 32000;
    CHECK(pad_buttons(&c, &r, 0) == B(PB_LUP), "9 degrees off forward: still Up only");
    c.walk = 0; r.lx = 0; r.ly = 14000;
    CHECK(pad_buttons(&c, &r, 0) == B(PB_LUP), "gentle tilt switched off");
    pad_cfg_defaults(&c);
    memset(&r, 0, sizeof r); r.rt = 70;
    uint32_t on = pad_buttons(&c, &r, 0); r.rt = 55; uint32_t still = pad_buttons(&c, &r, on), fresh = pad_buttons(&c, &r, 0);
    CHECK(on == B(PB_RT) && still == on && fresh == 0, "trigger: no flicker around its threshold");
    c.trigger = 0; r.rt = 0;
    CHECK(pad_buttons(&c, &r, 0) == 0, "trigger threshold 0 with the trigger at rest: not pressed");
    pad_cfg_defaults(&c);
    memset(&r, 0, sizeof r); r.rx = 32767; pad_look(&c, &r, &x, &y);
    CHECK(fabsf(x - c.speed_x) < 0.01f && fabsf(y) < 0.01f, "look right, full tilt: full speed");
    r.rx = 0; r.ry = 32767; pad_look(&c, &r, &x, &y); float up = y; c.invert = 1; pad_look(&c, &r, &x, &y);
    CHECK(fabsf(up + c.speed_y) < 0.01f && fabsf(y - c.speed_y) < 0.01f, "look up is negative; inverted is positive");
    c.invert = 0; r.ry = -32768; r.rx = -32768; pad_look(&c, &r, &x, &y);
    CHECK(x < 0 && y > 0 && x >= -c.speed_x, "extreme corner stays in range");
    c.swap = 1; memset(&r, 0, sizeof r); r.lx = 32767; pad_look(&c, &r, &x, &y);
    CHECK(x > 200 && !(pad_buttons(&c, &r, 0) & (B(PB_LRIGHT))), "swapped sticks: the left one looks");
    c.swap = 0;

    uint32_t d = 0; pad_event e[2 * PB_COUNT];
    int n = pad_events(&d, B(PB_A), B(PB_A), e);
    CHECK(n == 1 && e[0].down == 1 && d == B(PB_A), "press: one down");
    n = pad_events(&d, B(PB_A), 0, e);
    CHECK(n == 0, "held: nothing");
    n = pad_events(&d, 0, 0, e);
    CHECK(n == 1 && e[0].down == 0 && d == 0, "release: one up");
    n = pad_events(&d, 0, B(PB_A), e);
    CHECK(n == 2 && e[0].down == 1 && e[1].down == 0 && d == 0, "tap within a frame: down then up");
    d = B(PB_A); n = pad_events(&d, B(PB_A), B(PB_A), e); int n2 = pad_events(&d, B(PB_A), 0, e + 8);
    CHECK(n == 1 && e[0].down == 0 && n2 == 1 && e[8].down == 1, "released and pressed again: up, then down next frame");

    pad_menu m; memset(&m, 0, sizeof m); int k[4];
    pad_menu_keys(&m, PM_PLAY, 0, 0, k);
    CHECK(pad_menu_keys(&m, PM_PLAY, B(PB_A) | B(PB_B) | B(PB_DUP), 1, k) == 0, "in play: A, B and D-pad send no keys");
    CHECK(pad_menu_keys(&m, PM_PLAY, B(PB_START), 2, k) == 1 && k[0] == PK_ESC, "in play: Start opens the menu");
    CHECK(pad_menu_keys(&m, PM_MENU, B(PB_START), 3, k) == 0, "the same Start press doesn't close it again");
    pad_menu_keys(&m, PM_MENU, 0, 4, k);
    CHECK(pad_menu_keys(&m, PM_MENU, B(PB_DDOWN), 10, k) == 1 && k[0] == PK_DOWN, "menu: D-pad down");
    CHECK(pad_menu_keys(&m, PM_MENU, B(PB_DDOWN), 300, k) == 0 && pad_menu_keys(&m, PM_MENU, B(PB_DDOWN), 411, k) == 1, "held: repeats after a pause");
    CHECK(pad_menu_keys(&m, PM_MENU, B(PB_A), 420, k) == 1 && k[0] == PK_ENTER, "menu: A is Enter");
    CHECK(pad_menu_keys(&m, PM_MENU, B(PB_B), 430, k) == 1 && k[0] == PK_ESC, "menu: B is back");
    pad_menu_keys(&m, PM_CUTSCENE, 0, 440, k);
    CHECK(pad_menu_keys(&m, PM_CUTSCENE, B(PB_A), 450, k) == 1 && k[0] == PK_SPACE, "cutscene: A skips");
    pad_menu_keys(&m, PM_UNKNOWN, 0, 460, k);
    CHECK(pad_menu_keys(&m, PM_UNKNOWN, B(PB_B) | B(PB_START), 470, k) == 0, "unknown game state: no keys");
    return fails != 0;
}
