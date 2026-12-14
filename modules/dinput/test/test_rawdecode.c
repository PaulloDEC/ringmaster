#include "../rawmouse.h"
#include "../coalesce.h"
#include <stdio.h>
#include <string.h>

static int fails;
static void expect(const char *name, int got_n, const rm_record *got, int want_n, const rm_record *want)
{
    int ok = got_n == want_n;
    for (int i = 0; ok && i < want_n; i++) ok = got[i].kind == want[i].kind && got[i].value == want[i].value;
    printf("%-40s %s\n", name, ok ? "PASS" : "FAIL");
    if (!ok) { fails++; for (int i = 0; i < got_n; i++) printf("   [%d] kind=%u value=%d\n", i, got[i].kind, got[i].value); }
}

int main(void)
{
    rm_record r[16];
    { int n = rm_decode(0, 0, 0, 5, -3, r, 16);
      rm_record w[] = {{RM_DX,5},{RM_DY,-3}}; expect("relative move", n, r, 2, w); }
    { int n = rm_decode(0, 0, 0, 0, 0, r, 16); expect("empty report", n, r, 0, NULL); }
    { int n = rm_decode(1 /*absolute*/, 0, 0, 30000, 20000, r, 16); expect("absolute movement ignored", n, r, 0, NULL); }
    { int n = rm_decode(0, 0x0001 /*left down*/, 0, 2, 0, r, 16);
      rm_record w[] = {{RM_DX,2},{RM_BUTTON0,0x80}}; expect("move then left down", n, r, 2, w); }
    { int n = rm_decode(0, 0x0008 /*right up*/, 0, 0, 0, r, 16);
      rm_record w[] = {{RM_BUTTON0+1,0}}; expect("right up", n, r, 1, w); }
    { int n = rm_decode(0, 0x0003 /*left down+up*/, 0, 0, 0, r, 16);
      rm_record w[] = {{RM_BUTTON0,0x80},{RM_BUTTON0,0}}; expect("click in one report keeps order", n, r, 2, w); }
    { int n = rm_decode(0, 0x0400, (uint16_t)(int16_t)-120, 0, 0, r, 16);
      rm_record w[] = {{RM_WHEEL,-120}}; expect("wheel down one notch", n, r, 1, w); }
    { int n = rm_decode(0, 0x0100 /*button5 down*/, 0, 0, 0, r, 16);
      rm_record w[] = {{RM_BUTTON0+4,0x80}}; expect("button 5", n, r, 1, w); }
    { int n = rm_decode(0, 0x0001, 0, 1, 1, r, 2);
      rm_record w[] = {{RM_DX,1},{RM_DY,1}}; expect("cap respected", n, r, 2, w); }
    printf(fails ? "\n%d FAILED\n" : "\nall passed\n", fails);
    return fails != 0;
}
