#include "../wheel.h"
#include <stdio.h>
static int fails;
#define CHECK(c, m) do { int ok_ = (c); printf("%-58s %s\n", m, ok_ ? "PASS" : "FAIL"); if (!ok_) fails++; } while (0)
int main(void)
{
    wheel_state w = {0};
    wheel_add(&w, 120);
    CHECK(wheel_frame(&w) == 1 && wheel_frame(&w) == 0 && wheel_frame(&w) == 0, "one notch: one frame on, then off");
    wheel_add(&w, 240);
    CHECK(wheel_frame(&w) == 1 && wheel_frame(&w) == 0 && wheel_frame(&w) == 1 && wheel_frame(&w) == 0, "two merged notches: two separate presses");
    wheel_add(&w, 120); int a = wheel_frame(&w); wheel_add(&w, 120); int b = wheel_frame(&w), c = wheel_frame(&w);
    CHECK(a == 1 && b == 0 && c == 1, "notches in neighbouring frames get a gap between");
    wheel_frame(&w);
    wheel_add(&w, 40); wheel_add(&w, 40); int early = wheel_frame(&w); wheel_add(&w, 40);
    CHECK(early == 0 && wheel_frame(&w) == 1, "fine-grained wheel: parts add up to a notch");
    wheel_frame(&w);
    wheel_add(&w, 480); wheel_add(&w, -120);
    CHECK(wheel_frame(&w) == -1 && wheel_frame(&w) == 0 && wheel_frame(&w) == 0, "change of direction drops what was waiting");
    wheel_add(&w, 120 * 50); int n = 0; for (int i = 0; i < 200; i++) n += wheel_frame(&w);
    CHECK(n == WHEEL_MAX_PENDING, "a hard spin is capped");
    return fails != 0;
}
