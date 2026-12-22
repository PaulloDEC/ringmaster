#ifndef PRECISETIME_H
#define PRECISETIME_H
#include <windows.h>
/* Millisecond clock with the same zero as GetTickCount, read from the
 * high-resolution counter (GetTickCount itself only moves every ~15.6 ms). */
DWORD WINAPI pt_tick(void);
/* Point client.exe's GetTickCount import at pt_tick. Returns 1 on success. */
int pt_install(void);
void *iat_replace(const char *dll, const char *func, void *to);   /* one of the EXE's imports; returns the old one */
#endif
