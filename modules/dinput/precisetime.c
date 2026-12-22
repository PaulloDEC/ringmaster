/*
 * Precise frame clock for the engine.
 *
 * client.exe reads GetTickCount() once per frame (0x1cd42c3) as the frame's
 * "now", and its mouse filter measures each frame's movement against the
 * previous frame's "now". GetTickCount only changes every ~15.6 ms, so above
 * ~64 fps many frames see no time pass and the view turns at about 64 Hz
 * however fast the game draws. Here client.exe's GetTickCount import is
 * pointed at a 1 ms clock taken from QueryPerformanceCounter, starting from
 * the real GetTickCount value so time never jumps.
 */
#include "precisetime.h"
#include <string.h>

static LARGE_INTEGER s_freq, s_qpc0;
static DWORD s_tick0;
static int s_ready;

static void pt_init(void)
{
    if (s_ready) return;
    QueryPerformanceFrequency(&s_freq);
    QueryPerformanceCounter(&s_qpc0);
    s_tick0 = GetTickCount();
    s_ready = 1;
}

DWORD WINAPI pt_tick(void)
{
    if (!s_ready) pt_init();
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return s_tick0 + (DWORD)((t.QuadPart - s_qpc0.QuadPart) * 1000 / s_freq.QuadPart);
}

/* Point one of the EXE's own imports at another function; returns the old one, or NULL. */
void *iat_replace(const char *dll, const char *func, void *to)
{
    BYTE *base = (BYTE *)GetModuleHandleA(NULL);
    if (!base) return NULL;
    IMAGE_DOS_HEADER *dos = (IMAGE_DOS_HEADER *)base;
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(base + dos->e_lfanew);
    IMAGE_DATA_DIRECTORY *dir = &nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir->VirtualAddress) return NULL;
    void *real = (void *)GetProcAddress(GetModuleHandleA(dll), func), *was = NULL;
    for (IMAGE_IMPORT_DESCRIPTOR *d = (IMAGE_IMPORT_DESCRIPTOR *)(base + dir->VirtualAddress); d->Name; d++) {
        if (_stricmp((const char *)(base + d->Name), dll) != 0) continue;
        IMAGE_THUNK_DATA *names = (IMAGE_THUNK_DATA *)(base + (d->OriginalFirstThunk ? d->OriginalFirstThunk : d->FirstThunk));
        IMAGE_THUNK_DATA *iat = (IMAGE_THUNK_DATA *)(base + d->FirstThunk);
        for (; names->u1.AddressOfData; names++, iat++) {
            int match = 0;
            if (!(names->u1.Ordinal & IMAGE_ORDINAL_FLAG) && d->OriginalFirstThunk) {
                IMAGE_IMPORT_BY_NAME *ibn = (IMAGE_IMPORT_BY_NAME *)(base + names->u1.AddressOfData);
                match = strcmp((const char *)ibn->Name, func) == 0;
            } else if (real) {
                match = (void *)iat->u1.Function == real;
            }
            if (!match) continue;
            DWORD old;
            if (VirtualProtect(&iat->u1.Function, sizeof(void *), PAGE_READWRITE, &old)) {
                was = (void *)iat->u1.Function;
                iat->u1.Function = (ULONG_PTR)to;
                VirtualProtect(&iat->u1.Function, sizeof(void *), old, &old);
            }
        }
    }
    return was;
}

int pt_install(void)
{
    pt_init();
    return iat_replace("kernel32.dll", "GetTickCount", (void *)pt_tick) != NULL;
}
