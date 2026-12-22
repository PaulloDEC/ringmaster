/* See gamefix.h, and docs/findings.md, "Sound and music". */
#include "gamefix.h"
#include "pad.h"
#include "precisetime.h"
#include "uiscale.h"
#include <stdio.h>
#include <string.h>

static int g_rate, g_ui;

static int put_code(BYTE *at, const BYTE *old, const BYTE *new_, SIZE_T n)
{
    DWORD prot; SIZE_T got = 0; BYTE now[128];
    if (n > sizeof now || !ReadProcessMemory(GetCurrentProcess(), at, now, n, &got) || got != n || memcmp(now, old, n)) return 0;
    if (!VirtualProtect(at, n, PAGE_EXECUTE_READWRITE, &prot)) return 0;
    memcpy(at, new_, n);
    VirtualProtect(at, n, prot, &prot);
    FlushInstructionCache(GetCurrentProcess(), at, n);
    return 1;
}

/* The engine refreshes volume and pan of a playing sound when 100 ms have passed
 * (client.exe 0x1d13c2b: add edi, 100). Make it 10. */
int gamefix_client(BYTE *client)
{
    static const BYTE old[] = { 0x83, 0xC7, 0x64, 0xC6, 0x86, 0x48, 0x06, 0, 0, 1 }, fix[] = { 0x83, 0xC7, 0x0A, 0xC6, 0x86, 0x48, 0x06, 0, 0, 1 };
    return put_code(client + 0x73C2B, old, fix, sizeof old);
}

/* ---- music synthesizer: the game opens it naming only its channel group, so it runs at Windows'
 * default rate (22050 Hz). The part of cshell 0x200ce869 that fills in the request and calls
 * IDirectMusic::CreatePort is replaced by a call to this. */
typedef struct { DWORD dwSize, dwValidParams, dwVoices, dwChannelGroups, dwAudioChannels, dwSampleRate, dwEffectFlags; BOOL fShare; DWORD pad; } PortParams;   /* the game's 0x24 bytes */
typedef struct { HRESULT (WINAPI **v)(void); } Com;
typedef HRESULT (WINAPI *PFN_CreatePort)(void *, const GUID *, PortParams *, void **, void *);
typedef ULONG (WINAPI *PFN_Release)(void *);

static HRESULT __attribute__((fastcall)) __attribute__((used)) open_port(BYTE *player, const GUID *port)
{
    Com *dm = *(Com **)(player + 0x41C); void **out = (void **)(player + 0x428);
    PFN_CreatePort create = (PFN_CreatePort)(void *)dm->v[5];
    PortParams p; HRESULT hr;
    memset(&p, 0, sizeof p);
    p.dwSize = sizeof p; p.dwChannelGroups = 1; p.dwValidParams = 2 | 8 /* DMUS_PORTPARAMS_CHANNELGROUPS | _SAMPLERATE */; p.dwSampleRate = (DWORD)g_rate;
    *out = NULL;
    hr = create(dm, port, &p, out, NULL);
    logf_("[music] synthesizer at %d Hz: 0x%08lx, got %lu Hz, %lu voices", g_rate, (unsigned long)hr, (unsigned long)p.dwSampleRate, (unsigned long)p.dwVoices);
    if (hr == S_OK) return hr;                    /* the game takes anything but 0 as a failure */
    if (*out) { Com *c = *out; ((PFN_Release)(void *)c->v[2])(c); *out = NULL; }
    memset(&p, 0, sizeof p);
    p.dwSize = sizeof p; p.dwChannelGroups = 1; p.dwValidParams = 2;       /* exactly what the game asks for */
    hr = create(dm, port, &p, out, NULL);
    logf_("[music] as the game asks: 0x%08lx, %lu Hz", (unsigned long)hr, (unsigned long)p.dwSampleRate);
    return hr;
}

int gamefix_cshell(BYTE *cs, int rate)
{
    static const BYTE a[] = { 0x6A, 0x24, 0x6A, 0x00, 0x8D, 0x45, 0xD8, 0x50, 0xE8 };                      /* 0x200ce8c6: memset(&params, 0, 0x24) */
    static const BYTE z[] = { 0x8B, 0x88, 0x1C, 0x04, 0, 0, 0x8B, 0x01, 0x52, 0xFF, 0x50, 0x14 };        /* ...0x200ce922: ->CreatePort */
    BYTE *at = cs + 0xCE8C6; enum { N = 0x5D };
    BYTE old[N], fix[N]; SIZE_T got = 0;
    if (!ReadProcessMemory(GetCurrentProcess(), at, old, N, &got) || got != N || memcmp(old, a, sizeof a) || memcmp(old + N - sizeof z, z, sizeof z)) return 0;
    g_rate = rate;
    memset(fix, 0x90, N);
    static const BYTE args[] = { 0x8B, 0x8D, 0x8C, 0xFE, 0xFF, 0xFF,       /* mov ecx, [ebp-0x174]   this */
                                 0x8D, 0x95, 0x94, 0xFE, 0xFF, 0xFF,       /* lea edx, [ebp-0x16c]   the port's GUID */
                                 0xE8 };
    memcpy(fix, args, sizeof args);
    LONG rel = (LONG)((BYTE *)(void *)open_port - (at + sizeof args + 4)); memcpy(fix + sizeof args, &rel, 4);
    fix[sizeof args + 4] = 0xEB; fix[sizeof args + 5] = (BYTE)(N - (sizeof args + 6));      /* on to 0x200ce923, result in eax */
    return put_code(at, old, fix, N);
}

/* ---- character select. One second after it opens, its draw function (cshell 0x20008b90) starts the
 * lights' fade and returns without drawing that frame. The original's back buffer still held an earlier
 * picture; ours starts black, so the 3D scene blinked. Same fade, then on to the normal drawing. */
int gamefix_charselect(BYTE *cs)
{
    static const BYTE was[] = {
        0x8B, 0xB6, 0x88, 0, 0, 0, 0x83, 0x7E, 0x08, 0x01, 0x75, 0x29, 0xD9, 0x46, 0x10, 0xD8, 0x76, 0x0C,
        0xC7, 0x46, 0x0C, 0, 0, 0xC0, 0x3F, 0xC7, 0x46, 0x08, 0, 0, 0, 0, 0x5F, 0xD8, 0x0D, 0, 0, 0, 0,
        0xD9, 0x5E, 0x10, 0x5E, 0x5B, 0x81, 0xC4, 0xB4, 0x01, 0, 0, 0xC2, 0x04, 0,
        0xC7, 0x46, 0x10, 0, 0, 0, 0, 0xC7, 0x46, 0x0C, 0, 0, 0xC0, 0x3F, 0xC7, 0x46, 0x08, 0, 0, 0, 0,
        0x5F, 0x5E, 0x5B, 0x81, 0xC4, 0xB4, 0x01, 0, 0, 0xC2, 0x04, 0 };
    static const BYTE now[] = {
        0x8B, 0x86, 0x88, 0, 0, 0,              /* mov eax, [esi+0x88]   the light; esi stays the page */
        0x83, 0x78, 0x08, 0x01, 0x75, 0x11,     /* fading? */
        0xD9, 0x40, 0x10, 0xD8, 0x70, 0x0C, 0xD8, 0x0D, 0, 0, 0, 0, 0xD9, 0x58, 0x10, 0xEB, 0x07,    /* how far x 1.5 */
        0xC7, 0x40, 0x10, 0, 0, 0, 0,           /* no: from the start */
        0xC7, 0x40, 0x0C, 0, 0, 0xC0, 0x3F, 0xC7, 0x40, 0x08, 0, 0, 0, 0,
        0xEB, 0 };                              /* on to 0x20008c24 */
    enum { N = sizeof was };
    _Static_assert(sizeof was == 0x56, "0x20008bce..0x20008c23");
    BYTE old[N], fix[N]; BYTE *half = cs + 0xFD244;      /* 1.5 */
    memcpy(old, was, N); memcpy(old + 35, &half, 4);
    memset(fix, 0x90, N); memcpy(fix, now, sizeof now); memcpy(fix + 20, &half, 4);
    fix[sizeof now - 1] = (BYTE)(N - sizeof now);
    return put_code(cs + 0x8BCE, old, fix, N);
}

/* ---- the game code is a DLL the engine loads with LoadLibraryA, from a copy with a temporary name */
static HMODULE (WINAPI *g_load)(LPCSTR);
static HMODULE WINAPI my_LoadLibraryA(LPCSTR name)
{
    HMODULE m = g_load(name);
    DWORD err = GetLastError();
    if (m && is_cshell((const BYTE *)m))
        logf_("[game] character select blink: %s", gamefix_charselect((BYTE *)m) ? "fixed" : "left alone (already done, or other code there)");
    if (m && is_cshell((const BYTE *)m) && g_ui)
        logf_("[ui] menu and HUD hooks: %s", uiscale_cshell((BYTE *)m) ? "in place" : "left out (already done, or other code there)");
    if (m && is_cshell((const BYTE *)m) && g_rate)
        logf_("[music] game code loaded: synthesizer request %s", gamefix_cshell((BYTE *)m, g_rate) ? "changed" : "left alone (already done, or other code there)");
    SetLastError(err);
    return m;
}

void gamefix_install(const char *ini)
{
    BYTE *exe = (BYTE *)GetModuleHandleA(NULL);
    if (GetPrivateProfileIntA("Sound", "SmoothPanning", 1, ini))
        logf_("[sound] smooth panning: %s", gamefix_client(exe) ? "on" : "not applied (other code there)");
    g_rate = (int)GetPrivateProfileIntA("Sound", "MusicRate", 44100, ini);
    if (g_rate && g_rate < 11025) g_rate = 11025;
    if (g_rate > 48000) g_rate = 48000;
    g_ui = GetPrivateProfileIntA("Proxy", "MenuHudHooks", 1, ini) != 0;      /* what they do is set in ringmaster_ren.ini */
    {
        g_load = (void *)iat_replace("kernel32.dll", "LoadLibraryA", (void *)my_LoadLibraryA);
        logf_("[music] synthesizer rate %d Hz: %s", g_rate, g_load ? "ready" : "not applied (import not found)");
    }
}
