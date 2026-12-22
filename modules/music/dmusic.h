/* Ringmaster's music player in DirectMusic's place: the game asks Windows for DirectMusic's objects by CoCreateInstance, and gets these. */
#ifndef RM_DMUSIC_H
#define RM_DMUSIC_H
#include <windows.h>
/* `log` as printf. 1 = the game code's CoCreateInstance now comes here first */
int music_install(HMODULE cshell, int rate, void (*log)(const char *, ...));
/* what it does; anything but DirectMusic goes on to Windows (tests call it straight) */
HRESULT WINAPI music_create(REFCLSID cls, IUnknown *outer, DWORD ctx, REFIID iid, void **out);
#endif
