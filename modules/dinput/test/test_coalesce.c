#include "../coalesce.h"
#include <stdio.h>
#include <string.h>

/* Mouse format as the engine builds it: X=0, Y=4, wheel=8 are axes, buttons from 12. */
static int axis(uint32_t ofs, void *ctx) { (void)ctx; return ofs == 0 || ofs == 4 || ofs == 8; }

static int fails;
#define E(o,d,t,s) {o,(uint32_t)(d),t,s}
static void check(const char *name, const co_event *in, int n, const co_event *want, int nw, int cap)
{
    co_event out[64]; memset(out, 0xAA, sizeof out);
    int got = co_coalesce(in, n, out, cap, axis, NULL);
    int ok = got == nw;
    for (int i = 0; ok && i < nw; i++) ok = !memcmp(&out[i], &want[i], sizeof(co_event));
    printf("%-34s %s (got %d, want %d)\n", name, ok ? "PASS" : "FAIL", got, nw);
    if (!ok) { fails++; for (int i = 0; i < got; i++) printf("   out[%d] ofs=%u data=%d ts=%u seq=%u\n", i,
        out[i].dwOfs, (int32_t)out[i].dwData, out[i].dwTimeStamp, out[i].dwSequence); }
}

int main(void)
{
    { co_event in[] = {E(0,3,10,1),E(4,-1,10,2),E(0,2,11,3),E(4,-2,11,4),E(0,1,12,5)};
      co_event w[]  = {E(0,6,12,5),E(4,-3,11,4)};
      check("merge X/Y, keep last ts/seq", in, 5, w, 2, 64); }
    { co_event in[] = {E(0,3,10,1),E(12,0x80,11,2),E(0,4,12,3),E(12,0,13,4),E(0,5,14,5)};
      co_event w[]  = {E(0,3,10,1),E(12,0x80,11,2),E(0,4,12,3),E(12,0,13,4),E(0,5,14,5)};
      check("button splits movement in order", in, 5, w, 5, 64); }
    { co_event in[] = {E(0,5,10,1),E(0,-5,11,2),E(4,1,12,3)};
      co_event w[]  = {E(4,1,12,3)};
      check("net-zero axis dropped", in, 3, w, 1, 64); }
    { co_event in[] = {E(8,120,10,1),E(8,120,11,2)};
      co_event w[]  = {E(8,240,11,2)};
      check("wheel merged", in, 2, w, 1, 64); }
    { check("empty input", NULL, 0, NULL, 0, 64); }
    { co_event in[] = {E(12,0x80,1,1),E(16,0x80,2,2),E(20,0x80,3,3)};
      co_event w[]  = {E(12,0x80,1,1),E(16,0x80,2,2)};
      check("output cap respected", in, 3, w, 2, 2); }
    { co_event in[] = {E(0,-100000,1,1),E(0,-100000,2,2)};
      co_event w[]  = {E(0,-200000,2,2)};
      check("large negative sums", in, 2, w, 1, 64); }
    printf(fails ? "\n%d FAILED\n" : "\nall passed\n", fails);
    return fails != 0;
}
