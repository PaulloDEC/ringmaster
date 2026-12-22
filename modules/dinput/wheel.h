/* Scroll wheel pacing - pure logic, unit tested.
 *
 * The engine switches an action on for every frame in which the wheel's value falls inside the
 * binding's range (the game's own wheel bindings use -120..-10 and 10..120), and the game acts
 * when the action goes from off to on. So each notch has to be one frame on and one frame off:
 * two notches merged into one event (240) fall outside the range, and notches in neighbouring
 * frames read as one long press. Fine-grained wheels send parts of a notch; they are added up. */
#ifndef KPC_WHEEL_H
#define KPC_WHEEL_H

#define WHEEL_NOTCH       120
#define WHEEL_MAX_PENDING 6      /* notches kept waiting; a hard spin doesn't go on for seconds */
#define WHEEL_EVENT       60     /* value handed to the engine per notch: mid-range of 10..120 */

typedef struct { int acc; int pending; int gap; } wheel_state;

void wheel_add(wheel_state *w, int delta);
int  wheel_frame(wheel_state *w);    /* once per frame: +1 up, -1 down, 0 nothing */
#endif
