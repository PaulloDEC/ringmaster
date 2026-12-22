/* Controller logic - pure, no Windows calls, unit tested. Shared with the launcher (its
 * "press a button" box uses the same names and the same stick-to-button rules).
 *
 * The engine sees the controller as its one joystick with buttons only, plus two look axes:
 * the game never finished analogue movement (cshell 0x200e4a15 reads AxisForwardBackward and
 * AxisLeftRight and throws them away), so the sticks also act as direction buttons, and a
 * gentle tilt is a button of its own (bound to Slow = walk by default). */
#ifndef KPC_PADLOGIC_H
#define KPC_PADLOGIC_H
#include <stdint.h>

enum {
    PB_A, PB_B, PB_X, PB_Y, PB_LB, PB_RB, PB_BACK, PB_START, PB_LS, PB_RS, PB_LT, PB_RT,
    PB_DUP, PB_DDOWN, PB_DLEFT, PB_DRIGHT,
    PB_LUP, PB_LDOWN, PB_LLEFT, PB_LRIGHT, PB_LTILT,     /* move stick as directions; gentle tilt */
    PB_RUP, PB_RDOWN, PB_RLEFT, PB_RRIGHT,               /* look stick as directions */
    PB_COUNT
};
#define PBIT(b) (1u << (b))

/* names of the joystick's objects, as they appear in autoexec.cfg */
extern const char *const pad_button_name[PB_COUNT];
#define PAD_AXIS_X "Pad Look X"
#define PAD_AXIS_Y "Pad Look Y"

typedef struct {            /* XINPUT_GAMEPAD */
    uint16_t buttons; uint8_t lt, rt; int16_t lx, ly, rx, ry;
} pad_raw;

typedef struct {
    float dz_move, dz_look; /* dead zones, 0..1 */
    float trigger;          /* how far a trigger counts as pressed, 0..1 */
    float walk;             /* move stick tilt (after the dead zone) up to which PB_LTILT is on; 0 = never */
    float speed_x, speed_y; /* full-tilt look speed, degrees per second */
    float curve;            /* exponent: 1 = even, 2 = finer control near the centre */
    int invert, swap;       /* invert look; swap the sticks' jobs */
} pad_cfg;

void pad_cfg_defaults(pad_cfg *c);
/* All buttons for one reading. prev = the last result, for a little hysteresis. */
uint32_t pad_buttons(const pad_cfg *c, const pad_raw *r, uint32_t prev);
/* Look speed for one reading, degrees per second; positive = right / down. */
void pad_look(const pad_cfg *c, const pad_raw *r, float *vx, float *vy);

/* One frame's button events for the engine. delivered = what the engine believes; now = held;
 * tapped = went down at some point since the last frame. Returns the number of events.
 * A tap shorter than a frame gives down + up; the engine handles that order within one batch,
 * but not up + down (it applies releases last), so a release and a new press are spread over
 * two frames. */
typedef struct { uint8_t button, down; } pad_event;
int pad_events(uint32_t *delivered, uint32_t now, uint32_t tapped, pad_event *out);

/* Menu keys. What the game is showing decides what the buttons mean. */
typedef enum { PM_UNKNOWN, PM_PLAY, PM_CUTSCENE, PM_MENU, PM_MOVIE } pad_mode;
enum { PK_NONE = 0, PK_ENTER = 0x0D, PK_ESC = 0x1B, PK_SPACE = 0x20,
       PK_LEFT = 0x25, PK_UP = 0x26, PK_RIGHT = 0x27, PK_DOWN = 0x28 };   /* = VK_ codes */
typedef struct { uint32_t prev; pad_mode mode; int rep_key; double rep_at; } pad_menu;
#define PAD_REP_FIRST 400.0
#define PAD_REP_NEXT  110.0
/* keys to press now (up to 4); t in ms */
int pad_menu_keys(pad_menu *m, pad_mode mode, uint32_t now, double t, int *keys);
#endif
