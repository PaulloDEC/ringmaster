/* install.c by itself, for inst_test.py: <command> <game folder> [number]; carries its own pack */
#include "../../install.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int calls, lastp; static void pr(int p, const char *w) { (void)w; calls++; lastp = p; }
int main(int c, char **v)
{
    static const char *st[] = { "NONE", "NODATA", "FOREIGN", "BROKEN", "10", "MIXED", "113", "READY" }, *act[] = { "add", "replace", "move" };
    char me[MAX_PATH], err[512] = ""; static Scan s; GetModuleFileNameA(NULL, me, sizeof me);
    if (c < 3) return 2;
    if (!pack_open(me)) { printf("no pack\n"); return 2; }
    if (!strcmp(v[1], "scan")) {
        inst_scan(v[2], &s, pr); printf("state %s steps %d unknown %d rm %d media %d writable %d build %d undo %d\n", st[s.st], s.nsteps, s.unknown, s.had_rm, s.missing_media, inst_writable(v[2]), inst_done_build(v[2]), inst_can_undo(v[2]));
        if (s.list[0]) { for (char *p = s.list; *p; p++) if (*p == '\r') *p = ' '; else if (*p == '\n') *p = ','; printf("list %s\n", s.list); }
        for (int i = 0; i < s.nsteps; i++) printf("%s %s\n", act[s.step[i].act], s.step[i].path);
    } else if (!strcmp(v[1], "apply")) {
        inst_test_fail = c > 3 ? atoi(v[3]) : 0; inst_scan(v[2], &s, NULL);
        int ok = inst_apply(v[2], &s, pr, err, sizeof err); if (ok) inst_set_done(v[2]);
        printf("apply %d %s\n", ok, err);
    } else if (!strcmp(v[1], "undo")) { int ok = inst_undo(v[2], err, sizeof err); printf("undo %d %s\n", ok, err); }
    else if (!strcmp(v[1], "vs")) { int n = inst_virtualstore(v[2], err, sizeof err); printf("vs %d %s\n", n, err); }
    else if (!strcmp(v[1], "find")) { char d[MAX_PATH] = ""; int ok = inst_find(d, sizeof d); printf("find %d %s\n", ok, d); }
    else if (!strcmp(v[1], "hold")) { char p[MAX_PATH]; snprintf(p, sizeof p, "%s\\object.lto", v[2]); HANDLE h = CreateFileA(p, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); inst_scan(v[2], &s, NULL); int ok = inst_apply(v[2], &s, pr, err, sizeof err); printf("hold %d %s\n", ok, err); CloseHandle(h); }
    return 0;
}
