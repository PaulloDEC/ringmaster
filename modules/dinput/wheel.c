#include "wheel.h"

void wheel_add(wheel_state *w, int delta)
{
    if ((delta > 0 && (w->acc < 0 || w->pending < 0)) || (delta < 0 && (w->acc > 0 || w->pending > 0)))
        w->acc = w->pending = 0;                 /* changed direction: forget what was waiting */
    w->acc += delta;
    while (w->acc >= WHEEL_NOTCH)  { w->acc -= WHEEL_NOTCH; if (w->pending <  WHEEL_MAX_PENDING) w->pending++; }
    while (w->acc <= -WHEEL_NOTCH) { w->acc += WHEEL_NOTCH; if (w->pending > -WHEEL_MAX_PENDING) w->pending--; }
}

int wheel_frame(wheel_state *w)
{
    if (w->gap) { w->gap = 0; return 0; }
    if (w->pending > 0) { w->pending--; w->gap = 1; return 1; }
    if (w->pending < 0) { w->pending++; w->gap = 1; return -1; }
    return 0;
}
