/* padsrc.c with a pipe as the PlayStation controller and fakexi.c as the Xbox one. */
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include "padsrc.h"
#include "dspad.h"
const char *padsrc_test_path; ds_model padsrc_test_model = DS_PS5; DWORD padsrc_test_len = 64;
typedef struct { DWORD p; WORD b; BYTE lt, rt; SHORT lx, ly, rx, ry; } ST;
static int fails; static char lastlog[512];
#define CHECK(c, ...) do { int ok_ = (c); printf(__VA_ARGS__); printf("  %s\n", ok_ ? "PASS" : "FAIL"); if (!ok_) fails++; } while (0)
static void lg(const char *f, ...) { va_list a; va_start(a, f); vsnprintf(lastlog, sizeof lastlog, f, a); va_end(a); printf("   log: %s\n", lastlog); }
static HANDLE srv(void) { return CreateNamedPipeA("\\\\.\\pipe\\rmpad", PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED, PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE, 1, 65536, 65536, 0, NULL); }
static void rep(HANDLE h, int b0, int b1, int lx) { BYTE r[64] = { 1, lx, 128, 128, 128 }; r[8] = b0; r[9] = b1; OVERLAPPED o = { 0 }; o.hEvent = CreateEventA(NULL, TRUE, FALSE, NULL); DWORD n; if (!WriteFile(h, r, 64, &n, &o)) GetOverlappedResult(h, &o, &n, TRUE); CloseHandle(o.hEvent); }
static pad_raw P; static pad_kind K;
static double worst;
static void run(int ms) { ULONGLONG e = GetTickCount64() + ms; LARGE_INTEGER a, b, f; QueryPerformanceFrequency(&f); do { QueryPerformanceCounter(&a); K = padsrc_read(&P); QueryPerformanceCounter(&b); double t = (b.QuadPart - a.QuadPart) * 1000.0 / f.QuadPart; if (t > worst) worst = t; Sleep(4); } while (GetTickCount64() < e); }
int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    HMODULE x = LoadLibraryA("xinput1_4.dll"); volatile ST *st = (void *)GetProcAddress(x, "g_st"); volatile LONG *conn = (void *)GetProcAddress(x, "g_conn");
    padsrc_log = lg; *conn = 0; printf("%d-bit\n", (int)sizeof(void *) * 8);
    run(50); CHECK(K == PAD_NONE && !P.buttons, "nothing connected");
    HANDLE h = srv(); padsrc_test_path = "\\\\.\\pipe\\rmpad"; run(1200);
    CHECK(strstr(lastlog, "PlayStation 5 controller connected") != NULL, "found");
    CHECK(K == PAD_NONE, "no report yet: not in use");
    rep(h, 0x28, 0, 128); run(20); CHECK(K == PAD_PS && P.buttons == 0x1000, "cross arrives");
    run(300); CHECK(P.buttons == 0x1000, "held while no new reports come");
    for (int i = 0; i < 40; i++) rep(h, i & 1 ? 8 : 0x48, 0, i * 6);
    run(5); CHECK(P.buttons == 0 && P.lx == 39 * 6 * 257 - 32768, "40 reports at once: the newest counts");
    rep(h, 8, 0, 128); run(20);
    st->b = 0; *conn = 1; run(1200); CHECK(K == PAD_PS, "an Xbox pad appears, untouched: PlayStation stays");
    st->b = 0x2000; run(20); CHECK(K == PAD_XBOX && P.buttons == 0x2000, "Xbox pad pressed: takes over");
    rep(h, 0x28, 0, 128); run(20); CHECK(K == PAD_XBOX && P.buttons == 0x2000, "both pressed: no mixing");
    rep(h, 8, 0, 128); st->b = 0; run(700); rep(h, 8, 1, 128); run(20); CHECK(K == PAD_PS && P.buttons == 0x100, "back to PlayStation after a pause");
    CloseHandle(h); run(20); CHECK(K == PAD_XBOX && !P.buttons, "unplugged while held: let go, Xbox pad in use");
    *conn = 0; run(20); CHECK(K == PAD_NONE, "both gone");
    h = srv(); run(1200); rep(h, 8, 0x20, 128); run(20); CHECK(K == PAD_PS && P.buttons == 0x10, "plugged in again: options works");
    padsrc_test_path = NULL; run(1200); CHECK(K == PAD_NONE, "gone from Windows' list: closed");
    printf("longest single read %.2f ms\n", worst);
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails;
}
