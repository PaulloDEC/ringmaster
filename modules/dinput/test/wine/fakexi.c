#include <windows.h>
typedef struct { DWORD p; WORD b; BYTE lt, rt; SHORT lx, ly, rx, ry; } ST;
__declspec(dllexport) volatile ST g_st; __declspec(dllexport) volatile LONG g_conn = 1;
__declspec(dllexport) DWORD WINAPI XInputGetState(DWORD i, ST *s) { if (i || !g_conn) return 1167; *s = *(ST *)&g_st; return 0; }
