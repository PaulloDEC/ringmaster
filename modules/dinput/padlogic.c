#include "padlogic.h"
#include <math.h>

const char *const pad_button_name[PB_COUNT] = {
    "Pad A", "Pad B", "Pad X", "Pad Y", "Pad LB", "Pad RB", "Pad Back", "Pad Start",
    "Pad Left Stick Click", "Pad Right Stick Click", "Pad LT", "Pad RT",
    "Pad D-pad Up", "Pad D-pad Down", "Pad D-pad Left", "Pad D-pad Right",
    "Pad Move Up", "Pad Move Down", "Pad Move Left", "Pad Move Right", "Pad Move Gentle",
    "Pad Look Up", "Pad Look Down", "Pad Look Left", "Pad Look Right",
};

void pad_cfg_defaults(pad_cfg *c)
{
    c->dz_move = 0.24f; c->dz_look = 0.15f; c->trigger = 0.25f; c->walk = 0.5f;
    c->speed_x = 220; c->speed_y = 140; c->curve = 2.0f; c->invert = c->swap = 0;
}

/* round dead zone: length after it, 0..1, and the unit direction */
static float stick(int16_t x, int16_t y, float dz, float *ux, float *uy)
{
    float fx = x / 32767.0f, fy = y / 32767.0f, r = sqrtf(fx * fx + fy * fy);
    if (dz > 0.95f) dz = 0.95f;
    if (r <= dz || r <= 0.0001f) { *ux = *uy = 0; return 0; }
    *ux = fx / r; *uy = fy / r;
    float m = (r - dz) / (0.98f - dz);           /* the very edge isn't reached on every pad */
    return m > 1 ? 1 : m;
}

/* eight directions of 45 degrees: a diagonal presses both of its directions */
#define DIAG 0.3827f     /* sin 22.5 degrees */
static uint32_t dirs(int16_t x, int16_t y, float dz, uint32_t prev, int up, int down, int left, int right, float *mag)
{
    uint32_t held = PBIT(up) | PBIT(down) | PBIT(left) | PBIT(right);
    float ux, uy, m = stick(x, y, (prev & held) ? dz * 0.85f : dz, &ux, &uy);
    *mag = m;
    uint32_t b = 0;
    if (m <= 0) return 0;
#define LIM(bit) ((prev & PBIT(bit)) ? DIAG - 0.05f : DIAG + 0.02f)
    if (uy > LIM(up)) b |= PBIT(up);
    if (uy < -LIM(down)) b |= PBIT(down);
    if (ux < -LIM(left)) b |= PBIT(left);
    if (ux > LIM(right)) b |= PBIT(right);
    return b;
}

uint32_t pad_buttons(const pad_cfg *c, const pad_raw *r, uint32_t prev)
{
    static const struct { uint16_t x; uint8_t b; } map[] = {
        { 0x1000, PB_A }, { 0x2000, PB_B }, { 0x4000, PB_X }, { 0x8000, PB_Y },
        { 0x0100, PB_LB }, { 0x0200, PB_RB }, { 0x0020, PB_BACK }, { 0x0010, PB_START },
        { 0x0040, PB_LS }, { 0x0080, PB_RS },
        { 0x0001, PB_DUP }, { 0x0002, PB_DDOWN }, { 0x0004, PB_DLEFT }, { 0x0008, PB_DRIGHT },
    };
    uint32_t b = 0;
    for (unsigned i = 0; i < sizeof map / sizeof map[0]; i++) if (r->buttons & map[i].x) b |= PBIT(map[i].b);
    float tl = c->trigger - ((prev & PBIT(PB_LT)) ? 0.06f : 0), tr = c->trigger - ((prev & PBIT(PB_RT)) ? 0.06f : 0);
    if (r->lt > 0 && r->lt / 255.0f >= tl) b |= PBIT(PB_LT);
    if (r->rt > 0 && r->rt / 255.0f >= tr) b |= PBIT(PB_RT);

    int16_t mx = c->swap ? r->rx : r->lx, my = c->swap ? r->ry : r->ly;
    int16_t kx = c->swap ? r->lx : r->rx, ky = c->swap ? r->ly : r->ry;
    float m;
    uint32_t d = dirs(mx, my, c->dz_move, prev, PB_LUP, PB_LDOWN, PB_LLEFT, PB_LRIGHT, &m);
    b |= d;
    if (d && c->walk > 0 && m < c->walk + ((prev & PBIT(PB_LTILT)) ? 0.05f : 0)) b |= PBIT(PB_LTILT);
    b |= dirs(kx, ky, c->dz_look > 0.4f ? c->dz_look : 0.4f, prev, PB_RUP, PB_RDOWN, PB_RLEFT, PB_RRIGHT, &m);
    return b;
}

void pad_look(const pad_cfg *c, const pad_raw *r, float *vx, float *vy)
{
    float ux, uy;
    float m = stick(c->swap ? r->lx : r->rx, c->swap ? r->ly : r->ry, c->dz_look, &ux, &uy);
    if (m > 0) m = powf(m, c->curve);
    *vx = m * ux * c->speed_x;
    *vy = -m * uy * c->speed_y;              /* stick up (+y) looks up, as moving the mouse up */
    if (c->invert) *vy = -*vy;
}

int pad_events(uint32_t *delivered, uint32_t now, uint32_t tapped, pad_event *out)
{
    int n = 0;
    for (int b = 0; b < PB_COUNT; b++) {
        uint32_t bit = PBIT(b);
        if (!(*delivered & bit)) {
            if (now & bit) { out[n].button = (uint8_t)b; out[n++].down = 1; *delivered |= bit; }
            else if (tapped & bit) {
                out[n].button = (uint8_t)b; out[n++].down = 1;
                out[n].button = (uint8_t)b; out[n++].down = 0;
            }
        } else if (!(now & bit) || (tapped & bit)) {     /* released, or released and pressed again */
            out[n].button = (uint8_t)b; out[n++].down = 0; *delivered &= ~bit;
        }
    }
    return n;
}

int pad_menu_keys(pad_menu *m, pad_mode mode, uint32_t now, double t, int *keys)
{
    int n = 0;
    uint32_t went = now & ~m->prev;
    m->prev = now;
    if (mode != m->mode) { m->mode = mode; m->rep_key = PK_NONE; went = 0; }   /* a fresh press is needed */
    switch (mode) {
    case PM_PLAY:
        if (went & PBIT(PB_START)) keys[n++] = PK_ESC;       /* opens the menu */
        break;
    case PM_CUTSCENE:
        if (went & PBIT(PB_A)) keys[n++] = PK_SPACE;         /* the game's own skip key */
        if (went & PBIT(PB_START)) keys[n++] = PK_ESC;
        break;
    case PM_MOVIE:
        if (went & (PBIT(PB_A) | PBIT(PB_B) | PBIT(PB_START))) keys[n++] = PK_ESC;
        break;
    case PM_MENU: {
        if (went & PBIT(PB_A)) keys[n++] = PK_ENTER;
        if (went & (PBIT(PB_B) | PBIT(PB_START))) keys[n++] = PK_ESC;
        int k = PK_NONE;
        if (now & (PBIT(PB_DUP) | PBIT(PB_LUP))) k = PK_UP;
        else if (now & (PBIT(PB_DDOWN) | PBIT(PB_LDOWN))) k = PK_DOWN;
        else if (now & (PBIT(PB_DLEFT) | PBIT(PB_LLEFT))) k = PK_LEFT;
        else if (now & (PBIT(PB_DRIGHT) | PBIT(PB_LRIGHT))) k = PK_RIGHT;
        if (k != m->rep_key) { m->rep_key = k; m->rep_at = t + PAD_REP_FIRST; if (k) keys[n++] = k; }
        else if (k && t >= m->rep_at) { m->rep_at = t + PAD_REP_NEXT; keys[n++] = k; }
        break;
    }
    default: break;
    }
    return n;
}
