/* See gamefix.h, and docs/findings.md, "Sound and music". */
#include "gamefix.h"
#include "pad.h"
#include "precisetime.h"
#include "uiscale.h"
#include "../music/dmusic.h"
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

/* ---- characters turning. The engine smooths what the server moves: 1.1 updates long, from where the
 * object is shown now (client.exe 0x1cf2500). In its full object update a new position goes there unless the
 * server teleports the object (flag 0x200; 0x1d0ae98), but a new rotation only if flags & 0x204 is 0
 * (0x1d0b0bb), and 0x4 is the flag that says there is a rotation. So every turn sent this way jumps, 30 times
 * a second at the game's own rate, and nothing in the game asks for the other way (net flag 0x4). Here that
 * call goes through a check: characters and other models turn smoothly, except for teleports and for jumps of
 * more than 45 degrees, which are meant as jumps. World models (doors, fans) are left alone: how they turn
 * also decides whether they push the player.
 * The engine's 1.1 updates still look uneven: angles are packed to 6 bytes (steps of up to a degree), and the turn
 * hurries and waits with every update. Over TURN_UPDATES updates the speed is even (measured with the engine's own
 * code, 30 degrees a second at 100 fps: 26% uneven with 1.1, 7% with 3), at the price of 60 ms. */
#define TURN_UPDATES 3
typedef void (__cdecl *PFN_SetRot)(BYTE *net, BYTE *obj, const float *q, int fresh, int snap);
static PFN_SetRot g_setrot;
static void __cdecl set_rotation(BYTE *net, BYTE *obj, const float *q, int fresh, int snap)
{
    if (!fresh && !(snap & 0x200) && obj[0x76] == 1) {
        float *left = (float *)(obj + 0x114);
        /* the last rotation sent: still on the way there, or arrived */
        const float *c = (const float *)(obj + (*left > 0 ? 0x118 : 0x4C));
        float d = c[0] * q[0] + c[1] * q[1] + c[2] * q[2] + c[3] * q[3];
        float n = (c[0] * c[0] + c[1] * c[1] + c[2] * c[2] + c[3] * c[3]) * (q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
        if (d * d >= 0.853553f * n) {              /* cos^2 of half of 45 degrees */
            g_setrot(net, obj, q, 0, 0);
            if (*left > 0) *left = TURN_UPDATES * *(const float *)(net + 0x34);
            return;
        }
    }
    g_setrot(net, obj, q, fresh, snap);
}
int gamefix_turns(BYTE *client)
{
    static const BYTE was[] = { 0x83, 0xE0, 0x01, 0x81, 0xE2, 0x04, 0x02, 0, 0, 0x52, 0x50, 0x8D, 0x44, 0x24, 0x60, 0x50, 0x53, 0x57, 0xE8 };
    enum { N = sizeof was + 4 };
    BYTE *at = client + 0x6B0B8, old[N], fix[N]; LONG rel;
    memcpy(old, was, sizeof was); memcpy(fix, was, sizeof was);
    rel = (LONG)(0x52390 - (0x6B0B8 + N)); memcpy(old + sizeof was, &rel, 4);
    rel = (LONG)((BYTE *)(void *)set_rotation - (at + N)); memcpy(fix + sizeof was, &rel, 4);
    g_setrot = (PFN_SetRot)(void *)(client + 0x52390);
    return put_code(at, old, fix, N);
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

/* ---- crash on quitting. The end of the menus (cshell 0x2002a560) first deletes the object with the menus' cursor and crosshair
 * pictures (0xa4 bytes), then the pages; character select's end (0x200088a0) still clears four fields of that object. Mostly nothing
 * happens; when Windows has taken the memory back, the game crashes at 0x20023e81 (PaulloDEC, 28 Dec, on quitting). The object is closed
 * as before and only its memory isn't given back: 164 bytes each time the menus close. */
int gamefix_quit(BYTE *cs)
{
    static const BYTE old[] = { 0x57, 0xE8, 0x84, 0xAE, 0x0B, 0x00, 0x83, 0xC4, 0x04, 0x89, 0x5E, 0x18 };       /* 0x2002a594: push edi; call free; add esp, 4; mov [esi+0x18], ebx */
    BYTE fix[sizeof old]; memcpy(fix, old, sizeof old); memset(fix + 1, 0x90, 5);
    return put_code(cs + 0x2A594, old, fix, sizeof old);
}

/* ---- lightning to nowhere. The server's "lightning from this object to that one" (type 0x19; cshell 0x20060c50) makes
 * the effect even when the second object isn't on this PC, as with an enemy spawner whose top is out of sight: the server
 * hasn't sent it. The far end is then never filled in and the bolt runs to 0, 0, 0, the middle of the level (R2M1, PaulloDEC,
 * 22 Dec). The function checks the first object that way itself; here the same for the second, once the message is read. */
int gamefix_lightning(BYTE *cs)
{
    static const BYTE old[] = { 0x8B, 0xE8, 0x8B, 0x11, 0xFF, 0x52, 0x44, 0x88, 0x44, 0x24, 0x10 };   /* 0x20060daa: mov ebp, eax (the second object); read the last byte */
    BYTE *at = cs + 0x60DAA, fix[sizeof old], now[sizeof old], *c; LONG rel; SIZE_T got = 0;
    /* only for the game's code, and each copy of it gets a piece of its own that is never written again: it jumps back into that copy */
    if (!ReadProcessMemory(GetCurrentProcess(), at, now, sizeof now, &got) || got != sizeof now || memcmp(now, old, sizeof old)) return 0;
    if (!(c = VirtualAlloc(NULL, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE))) return 0;
    memcpy(c, old, sizeof old); c += sizeof old;
    *c++ = 0x85; *c++ = 0xED; *c++ = 0x0F; *c++ = 0x84; rel = (LONG)(cs + 0x61116 - (c + 4)); memcpy(c, &rel, 4); c += 4;      /* none: to the function's end */
    *c++ = 0xE9; rel = (LONG)(cs + 0x60DB5 - (c + 4)); memcpy(c, &rel, 4); c += 4;                                       /* else on as before */
    c -= sizeof old + 8 + 5;
    memset(fix, 0x90, sizeof fix); fix[0] = 0xE9; rel = (LONG)(c - (at + 5)); memcpy(fix + 1, &rel, 4);
    return put_code(at, old, fix, sizeof old);
}

/* ---- no music under Wine and Proton. All of the game's music is composed while it plays, from styles, chord maps and
 * templates (IDirectMusicComposer::ComposeSegmentFromTemplate). In Wine, up to Proton 11, that call only copies the template,
 * so there is nothing right to hear, and on the Steam Deck starting the menu music crashed the game (PaulloDEC, 22 Dec: no crash with
 * music off). The function that opens DirectMusic (cshell 0x200ce646) reports failure here, and the game goes on without
 * music by its own way for PCs that can't play it. */
int gamefix_nomusic(BYTE *cs)
{
    static const BYTE old[] = { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x08, 0x89, 0x4D, 0xF8 }, fix[] = { 0x31, 0xC0, 0xC3, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90 };
    return put_code(cs + 0xCE646, old, fix, sizeof old);
}
/* Crosshairs. The game has two sets of 8 pictures, "default" (c_Crosshair 1) and "triangle" (2), named by a table of pointers
 * (cshell 0x20123fcc for the second) that it copies when it starts. Here the second set's names are exchanged for those of
 * another folder. All 8 must load or the game shows no crosshair, so a picture that isn't there is stood in for: locked by near, near by
 * neutral, and the second piece (the _center ones, which auto-aim moves onto the target) by an empty picture. */
int gamefix_crosshair(BYTE *cs, const char *game, const char *name)
{
    static const char *const pic[8] = { "neutral", "target_near", "target_near_center", "target_locked", "target_locked_center", "clue_near", "clue_locked", "timer" };
    static const signed char instead[8] = { -1, 0, 8, 1, 2, 0, 5, 0 };      /* 8 = empty */
    static char use[8][128]; char path[MAX_PATH + 160]; const char **t = (const char **)(cs + 0x123FCC); int from[8]; DWORD prot;
    if (!name[0] || strlen(name) > 63 || strpbrk(name, "\\/:*?\"<>|") || strstr(name, "..")) return 0;
    if (IsBadReadPtr(t, 32)) return 0;
    for (int i = 0; i < 8; i++) {
        char want[96]; snprintf(want, sizeof want, "interface/crosshairs/triangle/%s.pcx", pic[i]);
        if (IsBadStringPtrA(t[i], 96) || strcmp(t[i], want)) return 0;
    }
    int empty = (snprintf(path, sizeof path, "%s\\interface\\crosshairs\\blank.pcx", game), GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES);
    for (int i = 0; i < 8; i++) {
        snprintf(path, sizeof path, "%s\\interface\\crosshairs\\%s\\%s.pcx", game, name, pic[i]);
        from[i] = GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES ? i : instead[i] == 8 ? 8 : instead[i] < 0 ? -1 : from[(int)instead[i]];
        if (from[i] < 0) return 0;                          /* no neutral.pcx: not a crosshair */
        if (from[i] == 8 && empty) snprintf(use[i], sizeof use[i], "interface/crosshairs/blank.pcx");
        else snprintf(use[i], sizeof use[i], "interface/crosshairs/%s/%s.pcx", name, pic[from[i] == 8 ? 0 : from[i]]);
    }
    if (!VirtualProtect(t, 32, PAGE_READWRITE, &prot)) return 0;
    for (int i = 0; i < 8; i++) t[i] = use[i];
    VirtualProtect(t, 32, prot, &prot);
    return 1;
}
/* The game's triangle was never finished: its neutral.pcx is the default's cross. Ours goes in its place, unless the player has one there. */
int gamefix_triangle(BYTE *cs, const char *game)
{
    const char **t = (const char **)(cs + 0x123FCC); char path[MAX_PATH + 64]; DWORD prot;
    if (IsBadReadPtr(t, 4) || IsBadStringPtrA(t[0], 96) || strcmp(t[0], "interface/crosshairs/triangle/neutral.pcx")) return 0;
    snprintf(path, sizeof path, "%s\\interface\\crosshairs\\triangle\\neutral.pcx", game);
    if (GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES) return 0;
    snprintf(path, sizeof path, "%s\\interface\\crosshairs\\triangle_neutral.pcx", game);
    if (GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES || !VirtualProtect(t, 4, PAGE_READWRITE, &prot)) return 0;
    t[0] = "interface/crosshairs/triangle_neutral.pcx";
    VirtualProtect(t, 4, prot, &prot);
    return 1;
}
static char g_cross[128];

static int g_nomusic, g_player;

/* ---- lens flares through walls. Four times a second a flare asks the engine for the first thing between it and the camera
 * (cshell 0x200561ea; the second kind of flare: 0x20057134). The engine only stops at walls that face the line's start, so a
 * flare on the back of a wall "sees" the camera through it. So the line is also drawn from the camera, against the level alone.
 * Many flares sit a little inside their own lamp (4 to 20 units in every level measured) and must stay: only a wall
 * the flare is well behind counts. This can hide a flare the game would show, never the other way round. */
#define FLARE_IN_LAMP 64.0f
typedef int (*PFN_Line)(float *query, float *hit);     /* from[3], to[3], ..., [9] flags, filter, its data, surface mask; hit: point[3], plane[4], object... */
static BYTE *g_flare_cs;
__attribute__((used, noinline)) static int flare_line(float *q, float *hit)
{
    PFN_Line line = *(PFN_Line *)(*(BYTE **)(g_flare_cs + 0x1C8DFC) + 0x118);
    int r = line(q, hit);
    const BYTE *shell = *(const BYTE **)(g_flare_cs + 0x1C8DE8);
    if (!shell) return r;
    const float *cam = (const float *)(shell + 0x64), *flare;
    if (q[3] == cam[0] && q[4] == cam[1] && q[5] == cam[2]) flare = q;
    else if (q[0] == cam[0] && q[1] == cam[1] && q[2] == cam[2]) flare = q + 3;
    else return r;
    float back[13], h[10] = { 0 }; DWORD fl;
    memcpy(back, q, sizeof back); memcpy(back, cam, 12); memcpy(back + 3, flare, 12);
    memcpy(&fl, &q[9], 4); fl &= ~1u; memcpy(&back[9], &fl, 4);        /* 1 = objects too; not here */
    if ((line(back, h) & 0xFF) != 1) return r;
    float deep = h[3] * flare[0] + h[4] * flare[1] + h[5] * flare[2] - h[6];
    if (deep < 0) deep = -deep;
    if (deep <= FLARE_IN_LAMP) return r;
    memcpy(hit, h, sizeof h);
    return 1;
}
int gamefix_flares(BYTE *cs)
{
    static const struct { DWORD at; BYTE old[6]; } site[2] = { { 0x561EA, { 0xFF, 0x90, 0x18, 0x01, 0, 0 } }, { 0x57134, { 0xFF, 0x91, 0x18, 0x01, 0, 0 } } };
    int n = 0;
    for (int i = 0; i < 2; i++) {
        BYTE now[6], fix[6] = { 0xE8, 0, 0, 0, 0, 0x90 }; SIZE_T got = 0;
        if (!ReadProcessMemory(GetCurrentProcess(), cs + site[i].at, now, 6, &got) || got != 6 || memcmp(now, site[i].old, 6)) return 0;
        LONG rel = (LONG)((BYTE *)(void *)flare_line - (cs + site[i].at + 5)); memcpy(fix + 1, &rel, 4);
        g_flare_cs = cs;
        n += put_code(cs + site[i].at, site[i].old, fix, 6);
    }
    return n == 2;
}

/* ---- a spawner whose top spins wildly (R3M3, 1 Jan). The server's spawner (object.lto 0x1009b060) turns its top by the time since its
 * last step: now (+0x300) less then (+0x304). The clock starts again when a saved game or a stored level is loaded; the code that runs then
 * (0x1009b017) sets "now" and "next" anew, but not "then". A spawner that wakes before its first quiet step gets one step of minus
 * hundreds of seconds: the turning speed (+0x2d4, 0 to 4.7) becomes -2501 and the wobble (+0x2e4, at most 1.18) 208, and both need just as
 * long to recover. Here time never runs backwards, and a top that is already spinning in a saved game is put right. */
void __cdecl spawner_times(BYTE *sp)
{
    float *now = (float *)(sp + 0x300), *then = (float *)(sp + 0x304), *spin = (float *)(sp + 0x2D4), *wobble = (float *)(sp + 0x2E4);
    if (*then > *now) *then = *now;
    if (*spin < 0) *spin = 0;
    if (*wobble > 2) *wobble = 0.001f;
}
void spawner_stub(void);
__asm__(".text\n.globl _spawner_stub\n_spawner_stub:\n\tpushal\n\tpushl %esi\n\tcall _spawner_times\n\taddl $4, %esp\n\tpopal\n\tmovl 0x2b8(%esi), %eax\n\tret\n");
int gamefix_spawner(BYTE *ob)
{
    static const BYTE old[] = { 0x8B, 0x86, 0xB8, 0x02, 0, 0, 0x83, 0xF8, 0x03, 0x0F, 0x87, 0x7D, 0x01, 0, 0 };     /* 0x1009b187: mov eax, [esi+0x2b8]; cmp eax, 3; ja */
    BYTE *at = ob + 0x9B187, fix[sizeof old]; memcpy(fix, old, sizeof old);
    LONG rel = (LONG)((BYTE *)(void *)spawner_stub - (at + 5)); fix[0] = 0xE8; memcpy(fix + 1, &rel, 4); fix[5] = 0x90;
    return put_code(at, old, fix, sizeof old);
}

/* ---- the game's own option pages (2 Jan: every page opened and changed in the real menus; findings.md). What Ringmaster doesn't use says so, and
 * what belongs to the launcher points there. All texts come through cshell's LoadStringA (0x200dcca0) by number. */
static const struct { UINT id; const char *text; } menu_text[] = {
    { 63, "T Junctions (unused)" }, { 67, "Triple Buffering (unused)" }, { 69, "Multi Texturing (unused)" }, { 71, "Optimized Surfaces (unused)" }, { 73, "Light Maps (unused)" }, { 548, "Textures (unused)" },
    { 311, "Renderer (see the launcher)" }, { 313, "Video Device (unused)" }, { 315, "Resolution (windowed mode only)" }, { 322, "Bit Depth (unused)" },
    { 553, "Not used here:" }, { 628, "use the launcher" }, { 559, "Up (unused)" }, { 561, "Down (unused)" }, { 563, "Left (unused)" }, { 565, "Right (unused)" },
    { 567, "Button 0 (unused)" }, { 569, "Button 1 (unused)" }, { 570, "Button 2 (unused)" }, { 571, "Button 3 (unused)" }, { 572, "Button 4 (unused)" }, { 573, "Button 5 (unused)" },
    { 574, "Slider 0 (unused)" }, { 576, "Slider 1 (unused)" }, { 578, "POV Up (unused)" }, { 580, "POV Down (unused)" }, { 582, "POV Left (unused)" }, { 584, "POV Right (unused)" },
};
static int (WINAPI *g_loadstring)(HINSTANCE, UINT, LPSTR, int);
static int WINAPI menu_LoadStringA(HINSTANCE inst, UINT id, LPSTR out, int n)
{
    for (unsigned i = 0; i < sizeof menu_text / sizeof menu_text[0]; i++)
        if (menu_text[i].id == id && out && n > 0) { lstrcpynA(out, menu_text[i].text, n); return lstrlenA(out); }
    return g_loadstring(inst, id, out, n);
}
static int menu_texts(BYTE *cs)
{
    void **slot = (void **)(cs + 0xFD188); void *real = (void *)GetProcAddress(GetModuleHandleA("user32.dll"), "LoadStringA"), *now = NULL; DWORD prot; SIZE_T got = 0;
    if (!real || !ReadProcessMemory(GetCurrentProcess(), slot, &now, 4, &got) || got != 4 || now != real || !VirtualProtect(slot, 4, PAGE_READWRITE, &prot)) return 0;
    g_loadstring = real; *slot = (void *)menu_LoadStringA; VirtualProtect(slot, 4, prot, &prot); return 1;
}
/* A list on a page: +0x140 its first text (64 bytes, then the next one), +0x144 how many, +0x148 the one shown. */
static BYTE *g_menu_cs;
static const char *list_text(const BYTE *l) { const char *t = *(const char *const *)(l + 0x140); for (int i = *(const int *)(l + 0x148); t && i > 0; i--) t = *(const char *const *)(t + 0x40); return t ? t : "None"; }
static void menu_console(const char *cmd)
{
    void ***con = *(void ****)(g_menu_cs + 0x1C8DE0); typedef void (__attribute__((thiscall)) *Run)(void *, const char *);
    logf_("[menu] %s", cmd); ((Run)(*con)[0x28 / 4])(con, cmd);
}
/* The mouse page's wheel lists (0x20024750). The game has up and down the wrong way round (up = -120..-10). Changing one half also lost the other, because of this:
 * when a page is shown, its lists go back to their first entry without showing it (0x20025f90), so the first press starts from the wrong place. That one line is taken out. */
static void __cdecl menu_wheel(void *list)
{
    const BYTE *up = *(BYTE **)(g_menu_cs + 0x128578), *down = *(BYTE **)(g_menu_cs + 0x12857C); char b[256] = "rangebind \"##mouse\" \"Wheel\""; (void)list;
    if (!up || !down) return;
    const char *u = list_text(up), *d = list_text(down); int n = (int)strlen(b);
    if (strcmp(u, "None")) n += snprintf(b + n, sizeof b - n, " 10.0 120.0 \"%.60s\"", u);
    if (strcmp(d, "None")) n += snprintf(b + n, sizeof b - n, " -120.0 -10.0 \"%.60s\"", d);
    if (!strcmp(u, "None") && !strcmp(d, "None")) snprintf(b + n, sizeof b - n, " 0 0 \"\"");
    menu_console(b);
}
/* What the joystick page sends (0x20019440, used by it and by the wheel): its "button 0" is the controller's first button here, so it would undo the launcher's layout. */
static void __cdecl menu_joystick(const char *fmt, ...) { (void)fmt; }
/* The crosshair list has None and Default only, and shows None for c_Crosshair 2. */
static char g_cross_name[64];
void __cdecl menu_crosshair(BYTE *list)
{
    typedef char *(__attribute__((thiscall)) *Add)(void *, const char *);
    ((Add)(void *)(g_menu_cs + 0x7BD0))(list + 0x140, g_cross_name); ++*(int *)(list + 0x144);
}
void menu_crosshair_stub(void);
DWORD *g_menu_options;
__asm__(".text\n.globl _menu_crosshair_stub\n_menu_crosshair_stub:\n\tpushal\n\tpushl %esi\n\tcall _menu_crosshair\n\taddl $4, %esp\n\tpopal\n\tmovl _g_menu_options, %ecx\n\tmovl (%ecx), %ecx\n\tret\n");
static int put_jump(BYTE *at, const BYTE *old, int n, void *to, BYTE op)
{
    BYTE fix[16]; LONG rel = (LONG)((BYTE *)to - (at + 5)); memcpy(fix, old, n); fix[0] = op; memcpy(fix + 1, &rel, 4); if (n > 5) memset(fix + 5, 0x90, n - 5);
    return put_code(at, old, fix, n);
}
/* 1 texts, 2 wheel, 4 joystick page, 8 crosshair list */
int gamefix_menus(BYTE *cs, const char *cross)
{
    int did = 0; g_menu_cs = cs; lstrcpynA(g_cross_name, cross, sizeof g_cross_name); g_menu_options = (DWORD *)(cs + 0x1D30E4);
    if (menu_texts(cs)) did |= 1;
    BYTE w[5] = { 0xA1 }; DWORD a = (DWORD)(ULONG_PTR)(cs + 0x128578); memcpy(w + 1, &a, 4);
    static const BYTE r0[] = { 0x6A, 0, 0x68 }, r1[] = { 0x6A, 1, 0x68 }, j[] = { 0x8B, 0x4C, 0x24, 0x04, 0x8D, 0x44, 0x24, 0x08 }, s[] = { 0x8B, 0x44, 0x24, 0x04, 0x51 }, sr[] = { 0xC3, 0x44, 0x24, 0x04, 0x51 };
    static const BYTE z[] = { 0x89, 0x86, 0x48, 0x01, 0, 0 }, nop6[] = { 0x90, 0x90, 0x90, 0x90, 0x90, 0x90 };
    if (put_code(cs + 0x25FAC, z, nop6, 6) && put_jump(cs + 0x24750, w, 5, (void *)menu_wheel, 0xE9) && put_code(cs + 0x25629, r0, r1, 3) && put_code(cs + 0x2563C, r1, r0, 3)) did |= 2;
    if (put_jump(cs + 0x19440, j, 8, (void *)menu_joystick, 0xE9) && put_code(cs + 0x19CF0, s, sr, 5) && put_code(cs + 0x19DE0, s, sr, 5)) did |= 4;
    BYTE o[6] = { 0x8B, 0x0D }; a = (DWORD)(ULONG_PTR)(cs + 0x1D30E4); memcpy(o + 2, &a, 4);
    if (put_jump(cs + 0x16655, o, 6, (void *)menu_crosshair_stub, 0xE8)) did |= 8;
    return did;
}

/* ---- the game code is a DLL the engine loads with LoadLibraryA, from a copy with a temporary name */
static HMODULE (WINAPI *g_load)(LPCSTR);
static HMODULE WINAPI my_LoadLibraryA(LPCSTR name)
{
    HMODULE m = g_load(name);
    DWORD err = GetLastError();
    if (m && gamefix_spawner((BYTE *)m)) logf_("[game] spawner tops spinning wildly after loading: fixed");      /* the server's half, object.lto */
    if (m && is_cshell((const BYTE *)m)) {
        logf_("[game] character select blink: %s", gamefix_charselect((BYTE *)m) ? "fixed" : "left alone (already done, or other code there)");
        logf_("[game] crash on quitting: %s", gamefix_quit((BYTE *)m) ? "fixed" : "left alone (already done, or other code there)");
        logf_("[game] lightning to a missing object: %s", gamefix_lightning((BYTE *)m) ? "fixed" : "left alone (already done, or other code there)");
        logf_("[game] lens flares through walls: %s", gamefix_flares((BYTE *)m) ? "fixed" : "left alone (already done, or other code there)");
        char game[MAX_PATH]; GetModuleFileNameA(NULL, game, sizeof game); char *cut = strrchr(game, '\\'); if (cut) *cut = 0;
        int own = g_cross[0] && gamefix_crosshair((BYTE *)m, game, g_cross);
        if (g_cross[0]) logf_("[game] crosshair \"%s\": %s", g_cross, own ? "in the triangle's place" : "not used (no neutral.pcx in its folder, or other code there)");
        logf_("[menu] the game's option pages: %d of 15", gamefix_menus((BYTE *)m, own ? g_cross : "Triangle"));
        if (!own) logf_("[game] triangle crosshair: %s", gamefix_triangle((BYTE *)m, game) ? "its missing picture filled in" : "left as it is");
    }
    if (m && is_cshell((const BYTE *)m) && g_player) {
        g_player = music_install(m, g_rate ? g_rate : 22050, logf_);
        logf_("[music] Ringmaster's own player: %s", g_player ? "in DirectMusic's place" : "not applied");
    }
    if (m && is_cshell((const BYTE *)m) && g_nomusic && !g_player)
        logf_("[music] Wine or Proton can't play this game's music by DirectMusic: %s", gamefix_nomusic((BYTE *)m) ? "music left out" : "not applied (already done, or other code there)");
    if (m && is_cshell((const BYTE *)m) && g_ui)
        logf_("[ui] menu and HUD hooks: %s", uiscale_cshell((BYTE *)m) ? "in place" : "left out (already done, or other code there)");
    if (m && is_cshell((const BYTE *)m) && g_rate && !g_player)
        logf_("[music] game code loaded: synthesizer request %s", gamefix_cshell((BYTE *)m, g_rate) ? "changed" : "left alone (already done, or other code there)");
    SetLastError(err);
    return m;
}

/* ---- tooltips and other text drawn by Windows. The engine draws it with TextOut into a picture of its own and then paints
 * every pixel that isn't quite black (client.exe 0x1d19be0). Windows 98 drew letters with hard edges; today's smooths them, so
 * the faint edges became solid too and the letters ran together. Ask for hard edges. */
typedef HFONT (WINAPI *PFN_CreateFontA)(int, int, int, int, int, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, LPCSTR);
static PFN_CreateFontA g_font;
HFONT WINAPI gamefix_font(int h, int w, int esc, int ori, int wt, DWORD it, DWORD un, DWORD st, DWORD cs, DWORD op, DWORD cp, DWORD q, DWORD pf, LPCSTR face)
{
    (void)q;
    return g_font(h, w, esc, ori, wt, it, un, st, cs, op, cp, NONANTIALIASED_QUALITY, pf, face);
}
int gamefix_fonts(void) { void *was = iat_replace("GDI32.dll", "CreateFontA", (void *)gamefix_font); if (was && was != (void *)gamefix_font) g_font = (PFN_CreateFontA)was; return g_font != NULL; }

/* ---- a debugging stop left in the engine. Its function that takes an object out of the world (client.exe 0x1cb4bd0) marks it
 * as gone (+0x2c, top bit) and, when it is handed one that is gone already, stops the program with an int3. The game did that while quitting
 * (1 Jan: Windows reported 80000003 at +0x14be1 three times, 9 s to quit). Now such a call does nothing, and the log says who made it. */
void __cdecl gone_twice(const DWORD *ebp, const BYTE *obj)
{
    static int n; if (++n > 20) return;
    DWORD by = ebp[1]; if (by == (DWORD)(ULONG_PTR)GetModuleHandleA(NULL) + 0xDD2C) by = ebp[4];      /* through the game's DeleteObject: who called that */
    char f[MAX_PATH] = "?"; const char *s = f; MEMORY_BASIC_INFORMATION m; DWORD base = 0;
    if (VirtualQuery((void *)(ULONG_PTR)by, &m, sizeof m) && m.Type == MEM_IMAGE && GetModuleFileNameA((HMODULE)m.AllocationBase, f, sizeof f)) { base = (DWORD)(ULONG_PTR)m.AllocationBase; if ((s = strrchr(f, '\\'))) s++; else s = f; }
    logf_("[game] an object taken away twice (type %d), asked by %s+%lx: ignored", obj[0x76], s, (unsigned long)(by - base));
}
void gone_stub(void);
__asm__(".text\n.globl _gone_stub\n_gone_stub:\n\tpushal\n\tpushl %esi\n\tpushl %ebp\n\tcall _gone_twice\n\taddl $8, %esp\n\tpopal\n\tpopl %edi\n\txorl %eax, %eax\n\tpopl %esi\n\tpopl %ebp\n\tret\n");
int gamefix_twice(BYTE *client)
{
    static const BYTE old[] = { 0xF7, 0x46, 0x2C, 0, 0, 0, 0x80, 0x74, 0x01, 0xCC };      /* 0x1cb4bd8: test [esi+0x2c], 0x80000000; je +1; int3 */
    BYTE *at = client + 0x14BD8, fix[sizeof old] = { 0xF6, 0x46, 0x2F, 0x80, 0x0F, 0x85 };        /* test byte [esi+0x2f], 0x80; jne gone_stub */
    LONG rel = (LONG)((BYTE *)(void *)gone_stub - (at + 10)); memcpy(fix + 6, &rel, 4);
    return put_code(at, old, fix, sizeof old);
}

void gamefix_install(const char *ini)
{
    logf_("[game] text drawn by Windows: %s", gamefix_fonts() ? "hard edges" : "left alone (no such import)");
    BYTE *exe = (BYTE *)GetModuleHandleA(NULL);
    if (GetPrivateProfileIntA("Sound", "SmoothPanning", 1, ini))
        logf_("[sound] smooth panning: %s", gamefix_client(exe) ? "on" : "not applied (other code there)");
    logf_("[game] engine's stop at an object taken away twice: %s", gamefix_twice(exe) ? "fixed" : "left alone (already done, or other code there)");
    if (GetPrivateProfileIntA("Game", "SmoothTurns", 1, ini))
        logf_("[game] smooth turning of characters: %s", gamefix_turns(exe) ? "on" : "not applied (other code there)");
    GetPrivateProfileStringA("Game", "Crosshair", "", g_cross, sizeof g_cross, ini);
    { HMODULE nt = GetModuleHandleA("ntdll.dll"); int wine = nt && GetProcAddress(nt, "wine_get_version"), want = (int)GetPrivateProfileIntA("Sound", "MusicPlayer", 0, ini);
      g_player = want != 2; g_nomusic = wine && want != 2; }
    g_rate = (int)GetPrivateProfileIntA("Sound", "MusicRate", 44100, ini);
    if (g_rate && g_rate < 11025) g_rate = 11025;
    if (g_rate > 48000) g_rate = 48000;
    g_ui = GetPrivateProfileIntA("Proxy", "MenuHudHooks", 1, ini) != 0;      /* what they do is set in ringmaster_ren.ini */
    {
        g_load = (void *)iat_replace("kernel32.dll", "LoadLibraryA", (void *)my_LoadLibraryA);
        logf_("[music] synthesizer rate %d Hz: %s", g_rate, g_load ? "ready" : "not applied (import not found)");
    }
}
