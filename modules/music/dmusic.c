/* See dmusic.h. Only what this game calls does anything (the list is in docs/music-plan.md); the rest answers "not implemented".
 * The objects are never handed to Windows, so they need no more than that. */
#define COBJMACROS
#define CINTERFACE
#define INITGUID
#include "dmusic.h"
#include <mmsystem.h>
#include <dmusici.h>
#include <stdio.h>
#include "player.h"

static void (*say)(const char *, ...);
static HRESULT (WINAPI *real_create)(REFCLSID, IUnknown *, DWORD, REFIID, void **);
static CRITICAL_SECTION lock; static MPlayer *player; static int g_rate = 44100; static HANDLE thread, wake;
#define LOCK EnterCriticalSection(&lock)
#define UNLOCK LeaveCriticalSection(&lock)

/* ---- objects: a table of functions, a count, and what the few of them that hold something need */
enum { O_PERF, O_LOADER, O_COMPOSER, O_MUSIC, O_PORT, O_STYLE, O_TEMPLATE, O_SEGMENT, O_OTHER, O_BAND };
typedef struct { const void *vtbl; LONG refs; int kind; MStyle *style; MTemplate tpl; int repeats; MUSIC_TIME start; char dir[MAX_PATH]; } Obj;
static Obj *make(int kind);

/* a function that takes n words off the stack and does nothing: 32-bit callees clean up themselves, so the count must be right */
static HRESULT WINAPI no2(Obj *o, DWORD a) { (void)o; (void)a; return E_NOTIMPL; }
static HRESULT WINAPI no3(Obj *o, DWORD a, DWORD b) { (void)o; (void)a; (void)b; return E_NOTIMPL; }
static HRESULT WINAPI no4(Obj *o, DWORD a, DWORD b, DWORD c) { (void)o; (void)a; (void)b; (void)c; return E_NOTIMPL; }
static HRESULT WINAPI no5(Obj *o, DWORD a, DWORD b, DWORD c, DWORD d) { (void)o; (void)a; (void)b; (void)c; (void)d; return E_NOTIMPL; }
static HRESULT WINAPI no6(Obj *o, DWORD a, DWORD b, DWORD c, DWORD d, DWORD e) { (void)o; (void)a; (void)b; (void)c; (void)d; (void)e; return E_NOTIMPL; }
static HRESULT WINAPI no7(Obj *o, DWORD a, DWORD b, DWORD c, DWORD d, DWORD e, DWORD f) { (void)o; (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; return E_NOTIMPL; }
static HRESULT WINAPI no8(Obj *o, DWORD a, DWORD b, DWORD c, DWORD d, DWORD e, DWORD f, DWORD g) { (void)o; (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; return E_NOTIMPL; }
static HRESULT WINAPI no9(Obj *o, DWORD a, DWORD b, DWORD c, DWORD d, DWORD e, DWORD f, DWORD g, DWORD h) { (void)o; (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; (void)h; return E_NOTIMPL; }
static HRESULT WINAPI ok2(Obj *o, DWORD a) { (void)o; (void)a; return S_OK; }
static HRESULT WINAPI ok1(Obj *o) { (void)o; return S_OK; }
static HRESULT WINAPI ok3(Obj *o, DWORD a, DWORD b) { (void)o; (void)a; (void)b; return S_OK; }
static HRESULT WINAPI ok4(Obj *o, DWORD a, DWORD b, DWORD c) { (void)o; (void)a; (void)b; (void)c; return S_OK; }
static HRESULT WINAPI none3(Obj *o, DWORD a, DWORD b) { (void)o; (void)a; (void)b; return S_FALSE; }        /* an empty list */

static ULONG WINAPI o_add(Obj *o) { return (ULONG)InterlockedIncrement(&o->refs); }
static ULONG WINAPI o_release(Obj *o)
{
    LONG n = InterlockedDecrement(&o->refs); if (n > 0) return (ULONG)n;
    if (o->style) { LOCK; mstyle_free(o->style); UNLOCK; }
    HeapFree(GetProcessHeap(), 0, o); return 0;
}
static HRESULT WINAPI o_query(Obj *o, REFIID iid, void **out) { (void)iid; if (!out) return E_POINTER; o_add(o); *out = o; return S_OK; }

/* ---- sound output: its own thread, 8 buffers of 10 ms. The device is opened when a piece starts and closed 3 seconds after the last
 * one ended, so start-up and movies have the sound card to themselves. */
#define NBUF 8
static DWORD WINAPI output(void *unused)
{
    static int16_t mem[NBUF][2 * 480]; WAVEHDR h[NBUF]; HWAVEOUT out = NULL; int frames = g_rate / 100, told = 0; (void)unused;
    HANDLE ev = CreateEventA(NULL, FALSE, FALSE, NULL); SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
    WAVEFORMATEX f = { WAVE_FORMAT_PCM, 2, (DWORD)g_rate, (DWORD)g_rate * 4, 4, 16, 0 };
    for (DWORD last = GetTickCount(), tried = last - 5000, busy = last - 4000;;) {
        LOCK; int on = mp_playing(player, NULL); UNLOCK;
        if (on) busy = GetTickCount();
        else if (GetTickCount() - busy > 3000) {
            if (out) { waveOutReset(out); for (int i = 0; i < NBUF; i++) waveOutUnprepareHeader(out, &h[i], sizeof h[i]); waveOutClose(out); out = NULL; }
            WaitForSingleObject(wake, INFINITE); busy = last = GetTickCount(); tried = last - 5000; continue;
        }
        if (!out && GetTickCount() - tried >= 2000) {
            tried = GetTickCount(); MMRESULT r = waveOutOpen(&out, WAVE_MAPPER, &f, (DWORD_PTR)ev, 0, CALLBACK_EVENT);
            if (r) { out = NULL; if (!told++) say("[music] no sound device yet (%u): trying again every 2 seconds", r); }
            else { static int once; if (!once++) say("[music] sound device open: %d Hz, %d ms ahead", g_rate, NBUF * 10); told = 0;
                for (int i = 0; i < NBUF; i++) { memset(&h[i], 0, sizeof h[i]); h[i].lpData = (char *)mem[i]; h[i].dwBufferLength = (DWORD)frames * 4; waveOutPrepareHeader(out, &h[i], sizeof h[i]); h[i].dwFlags |= WHDR_DONE; } }
        }
        if (!out) { Sleep(20); LOCK; for (DWORD now = GetTickCount(); now - last >= 10; last += 10) { mp_render(player, mem[0], frames); if (now - last > 1000) last = now - 10; } UNLOCK; continue; }   /* the piece goes on unheard */
        int bad = 0;
        for (int i = 0; i < NBUF && !bad; i++) if (h[i].dwFlags & WHDR_DONE) {
            LOCK; mp_render(player, mem[i], frames); UNLOCK;
            h[i].dwFlags &= ~WHDR_DONE; bad = waveOutWrite(out, &h[i], sizeof h[i]) != 0;
        }
        if (bad || WaitForSingleObject(ev, 1000) == WAIT_TIMEOUT) {
            int stuck = !bad; for (int i = 0; i < NBUF; i++) if (h[i].dwFlags & WHDR_DONE) stuck = 0;
            if (bad || stuck) { say("[music] sound device gone: opening it again"); waveOutReset(out); for (int i = 0; i < NBUF; i++) waveOutUnprepareHeader(out, &h[i], sizeof h[i]); waveOutClose(out); out = NULL; }
        }
        last = GetTickCount();
    }
    return 0;
}

/* ---- files */
static uint8_t *slurp(const char *path, long *n)
{
    HANDLE f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); if (f == INVALID_HANDLE_VALUE) return NULL;
    DWORD len = GetFileSize(f, NULL), got = 0; uint8_t *b = len && len < 100000000 ? malloc(len) : NULL;
    if (b && (!ReadFile(f, b, len, &got, NULL) || got != len)) { free(b); b = NULL; }
    CloseHandle(f); *n = (long)len; return b;
}
/* the last few banks: every style of a song uses the same one */
static struct { char path[MAX_PATH]; MBank *b; } banks[4]; static int bank_next;
static void addref(MBank *b) { __sync_add_and_fetch(&b->refs, 1); }
static MBank *bank(const char *path)
{
    for (int i = 0; i < 4; i++) if (banks[i].b && !lstrcmpiA(banks[i].path, path)) return banks[i].b;
    long n; uint8_t *d = slurp(path, &n); MBank *b = d ? mbank_parse(d, n) : NULL;
    if (!b) { say("[music] sample bank %s: %s", path, d ? "not readable" : "not found"); return NULL; }
    int k = bank_next++ & 3; LOCK; mbank_free(banks[k].b); UNLOCK; banks[k].b = b; lstrcpynA(banks[k].path, path, MAX_PATH);
    return b;
}
/* General MIDI, for the instruments of boss 1's music that come from no bank of the game's: Windows' own, or the few carried here */
static MBank *gm(void)
{
    static MBank *b; static int tried; if (tried) return b; tried = 1;
    char p[MAX_PATH]; UINT k = GetSystemDirectoryA(p, MAX_PATH - 20); long n = 0; uint8_t *d = NULL;
    if (k) { strcpy(p + k, "\\drivers\\gm.dls"); d = slurp(p, &n); b = d ? mbank_parse(d, n) : NULL; }
    if (!b && (k = GetWindowsDirectoryA(p, MAX_PATH - 30))) { strcpy(p + k, "\\Sysnative\\drivers\\gm.dls"); d = slurp(p, &n); b = d ? mbank_parse(d, n) : NULL; }   /* the 64-bit folder, seen from a 32-bit program */
    if (!b) {
        HMODULE me = NULL; GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)gm, &me);
        HRSRC r = FindResourceA(me, "MUSIC_BRASS", (LPCSTR)RT_RCDATA); HGLOBAL g = r ? LoadResource(me, r) : NULL;
        if (g && (d = malloc(n = (long)SizeofResource(me, r)))) { memcpy(d, LockResource(g), n); b = mbank_parse(d, n); }
        say("[music] General MIDI instruments: %s", b ? "Ringmaster's own few" : "none");
    } else say("[music] General MIDI instruments: Windows' own");
    return b;
}
static MStyle *load_style(const char *dir, const char *path)
{
    long n; uint8_t *d = slurp(path, &n); MStyle *s = d ? mstyle_parse(d, n) : NULL; free(d); if (!s) return NULL;
    const char *base = strrchr(path, '\\'); lstrcpynA(s->name, base ? base + 1 : path, sizeof s->name);
    int lost = 0;
    for (int c = 0; c < MCHANS; c++) { MChan *q = &s->ch[c]; char p[MAX_PATH + 80];
        if (!q->used) continue;
        MBank *b = NULL; if (q->file[0]) { snprintf(p, sizeof p, "%s%s", dir, q->file); b = bank(p); } else if (q->flags & MB_PATCH) b = gm();
        if (b && (q->inst = mbank_find(b, q->patch))) { addref(b); q->bank = b; }
        else if (q->flags & MB_PATCH) for (int i = 0; i < s->npat; i++) for (int k = 0; k < s->pat[i].np; k++) if (s->pat[i].p[k].ch == c && s->part[s->pat[i].p[k].part].nn) { lost |= 1 << c; }
    }
    if (lost) say("[music] %s: no instrument for channels %04x (some of the game's own files lack a few)", s->name, lost);
    return s;
}

/* ---- loader */
static HRESULT WINAPI l_dir(Obj *o, REFGUID cls, WCHAR *path, BOOL clear)
{
    (void)cls; (void)clear; if (!path) return E_POINTER;
    if (!WideCharToMultiByte(CP_ACP, 0, path, -1, o->dir, MAX_PATH - 2, NULL, NULL)) { o->dir[0] = 0; return E_INVALIDARG; }
    for (char *c = o->dir; *c; c++) if (*c == '/') *c = '\\';
    size_t n = strlen(o->dir); if (n && o->dir[n - 1] != '\\') strcat(o->dir, "\\");
    return S_OK;
}
static HRESULT WINAPI l_get(Obj *o, DMUS_OBJECTDESC *d, REFIID iid, void **out)
{
    (void)iid; if (!d || !out) return E_POINTER;
    if (!(d->dwValidData & DMUS_OBJ_FILENAME)) return DMUS_E_LOADER_NOFILENAME;             /* by name alone: the game asks again with the file */
    char file[MAX_PATH], path[2 * MAX_PATH]; if (!WideCharToMultiByte(CP_ACP, 0, d->wszFileName, -1, file, MAX_PATH, NULL, NULL)) return E_INVALIDARG;
    for (char *c = file; *c; c++) if (*c == '/') *c = '\\';
    snprintf(path, sizeof path, "%s%s", file[0] == '\\' || file[1] == ':' ? "" : o->dir, file);
    if (GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES) { say("[music] %s: not found", path); return DMUS_E_LOADER_FAILEDOPEN; }
    Obj *n = NULL;
    if (IsEqualGUID(&d->guidClass, &CLSID_DirectMusicStyle)) {
        MStyle *s = load_style(o->dir, path); if (!s) { say("[music] %s: not readable", path); return DMUS_E_LOADER_FAILEDCREATE; }
        if (!(n = make(O_STYLE))) { mstyle_free(s); return E_OUTOFMEMORY; } n->style = s;
    } else if (IsEqualGUID(&d->guidClass, &CLSID_DirectMusicSegment)) {
        long len; uint8_t *b = slurp(path, &len); MTemplate t; int ok = b && mtemplate_parse(b, len, &t); free(b);
        if (!ok) { say("[music] %s: not readable", path); return DMUS_E_LOADER_FAILEDCREATE; }
        if (!(n = make(O_TEMPLATE))) return E_OUTOFMEMORY;
        n->tpl = t;
    } else n = make(O_OTHER);                           /* the chord map (always the same) and the bank (comes with its style) */
    if (!n) return E_OUTOFMEMORY;
    *out = n; return S_OK;
}

/* a style's band: the player sets it up by itself, but the game asks for it when it loads a song */
static HRESULT WINAPI y_band(Obj *o, WCHAR *name, Obj **out) { (void)o; (void)name; if (!out) return E_POINTER; *out = make(O_BAND); return *out ? S_OK : E_OUTOFMEMORY; }
static HRESULT WINAPI y_bands(Obj *o, DWORD i, WCHAR *name) { (void)o; if (!name) return E_POINTER; if (i) return S_FALSE; name[0] = 0; return S_OK; }

/* ---- composer: a style and a template make a piece */
static HRESULT WINAPI c_make(Obj *o, Obj *style, Obj *tpl, WORD activity, void *map, Obj **out)
{
    (void)o; (void)activity; (void)map; if (!style || !tpl || !out) return E_POINTER; if (style->kind != O_STYLE || tpl->kind != O_TEMPLATE) return E_INVALIDARG;
    Obj *n = make(O_SEGMENT); if (!n) return E_OUTOFMEMORY;
    n->style = style->style; __sync_add_and_fetch(&n->style->refs, 1); n->tpl = tpl->tpl; *out = n; return S_OK;
}

/* ---- pieces */
static HRESULT WINAPI s_len(Obj *o, MUSIC_TIME *t) { if (!t) return E_POINTER; *t = o->tpl.len; return S_OK; }
static HRESULT WINAPI s_getrep(Obj *o, DWORD *n) { if (!n) return E_POINTER; *n = (DWORD)o->repeats; return S_OK; }
static HRESULT WINAPI s_setrep(Obj *o, DWORD n) { o->repeats = n > 0x7FFFFFF0 ? 0x7FFFFFF0 : (int)n; return S_OK; }
static HRESULT WINAPI s_start(Obj *o, MUSIC_TIME t) { o->start = t; return S_OK; }
static HRESULT WINAPI s_getstart(Obj *o, MUSIC_TIME *t) { if (!t) return E_POINTER; *t = o->start; return S_OK; }
static HRESULT WINAPI s_param(Obj *o, REFGUID type, DWORD group, DWORD index, MUSIC_TIME t, void *data) { (void)o; (void)type; (void)group; (void)index; (void)t; (void)data; return S_OK; }   /* load and unload instruments, choose a bank: done already */

/* ---- performance */
static int when(DWORD flags) { return flags & DMUS_SEGF_MEASURE ? MP_BAR : flags & DMUS_SEGF_BEAT ? MP_BEAT : MP_NOW; }
static const char *const whens[] = { "at once", "at the next beat", "at the next bar" };
static HRESULT WINAPI p_init(Obj *o, void **music, void *ds, HWND w)
{
    (void)o; (void)ds; (void)w;
    if (music) { if (*music) IUnknown_AddRef((IUnknown *)*music); else if (!(*music = make(O_MUSIC))) return E_OUTOFMEMORY; }
    LOCK; mp_stop(player, MP_NOW); mp_volume(player, 0); mp_groove(player, 0); UNLOCK;
    if (!wake) wake = CreateEventA(NULL, FALSE, FALSE, NULL);
    if (!thread) { DWORD id; thread = CreateThread(NULL, 0, output, NULL, 0, &id); }
    return thread ? S_OK : E_FAIL;
}
static HRESULT WINAPI p_play(Obj *o, Obj *s, DWORD flags, __int64 at, void **state)
{
    (void)o; (void)at; if (state) *state = NULL; if (!s) return E_POINTER; if (s->kind != O_SEGMENT || (flags & DMUS_SEGF_SECONDARY)) return E_INVALIDARG;
    LOCK; mp_play(player, s->style, &s->tpl, s->repeats, s->start, when(flags)); UNLOCK; SetEvent(wake);
    say("[music] %s, %s", s->style->name, whens[when(flags)]); return S_OK;
}
static HRESULT WINAPI p_stop(Obj *o, Obj *s, void *state, MUSIC_TIME t, DWORD flags)
{
    (void)o; (void)state; (void)t; LOCK; if (!s || (s->style && mp_playing(player, s->style))) mp_stop(player, when(flags)); UNLOCK; return S_OK;
}
static HRESULT WINAPI p_isplaying(Obj *o, Obj *s, void *state) { (void)o; (void)state; LOCK; int y = s ? s->style && mp_playing(player, s->style) : 0; UNLOCK; return y ? S_OK : S_FALSE; }
/* the game keeps this when it pauses, and hands it back as the piece's starting point: so, the place in the piece */
static HRESULT WINAPI p_time(Obj *o, REFERENCE_TIME *rt, MUSIC_TIME *mt) { (void)o; LOCK; int32_t t = mp_position(player); UNLOCK; if (rt) *rt = (REFERENCE_TIME)GetTickCount() * 10000; if (mt) *mt = t < 0 ? 0 : t; return S_OK; }
static HRESULT WINAPI p_get(Obj *o, REFGUID type, void *data, DWORD size) { (void)o; if (!data) return E_POINTER; memset(data, 0, size); (void)type; return S_OK; }
static HRESULT WINAPI p_set(Obj *o, REFGUID type, void *data, DWORD size)
{
    (void)o; if (!data) return E_POINTER;
    if (IsEqualGUID(type, &GUID_PerfMasterVolume) && size >= 4) { LOCK; mp_volume(player, *(long *)data); UNLOCK; return S_OK; }
    if (IsEqualGUID(type, &GUID_PerfMasterGrooveLevel) && size >= 1) { LOCK; mp_groove(player, *(signed char *)data); UNLOCK; return S_OK; }
    return DMUS_E_UNKNOWN_PROPERTY;
}
static HRESULT WINAPI p_close(Obj *o) { (void)o; LOCK; mp_stop(player, MP_NOW); UNLOCK; return S_OK; }

/* ---- "the sound card": one software synthesiser, always there */
static HRESULT WINAPI m_ports(Obj *o, DWORD i, DMUS_PORTCAPS *c) { (void)o; if (!c) return E_POINTER; if (i) return S_FALSE; c->dwFlags = DMUS_PC_DLS | DMUS_PC_SOFTWARESYNTH; c->dwClass = DMUS_PC_OUTPUTCLASS; return S_OK; }
static HRESULT WINAPI m_port(Obj *o, REFCLSID cls, void *params, Obj **out, IUnknown *outer) { (void)o; (void)cls; (void)params; (void)outer; if (!out) return E_POINTER; *out = make(O_PORT); return *out ? S_OK : E_OUTOFMEMORY; }
static HRESULT WINAPI m_default(Obj *o, GUID *g) { (void)o; if (!g) return E_POINTER; *g = CLSID_DirectMusicSynth; return S_OK; }
static HRESULT WINAPI t_caps(Obj *o, DMUS_PORTCAPS *c) { return m_ports(o, 0, c); }

#define F(x) ((void *)(x))
#define UNK F(o_query), F(o_add), F(o_release)
static const void *const vt_perf[44] = { UNK, F(p_init), F(p_play), F(p_stop), F(no3), F(no2), F(no2), F(no2), F(no2), F(no2), F(no3), F(no4) /* a 64-bit time counts for two */, F(p_isplaying), F(p_time), F(no3), F(no2), F(no2), F(no2), F(no3), F(no2),
    F(ok2), F(ok2), F(ok2), F(ok2), F(ok4), F(no5), F(no5), F(no9), F(no3), F(no7), F(no6), F(p_get), F(p_set), F(no2), F(no2), F(no3), F(p_close), F(no5), F(no6), F(no6), F(no7), F(no7) };
static const void *const vt_seg[26] = { UNK, F(s_len), F(no2), F(s_getrep), F(s_setrep), F(no2), F(no2), F(no5), F(no3), F(no3), F(no2), F(no4), F(no2), F(no2), F(ok2), F(ok2), F(no7), F(s_param), F(no4), F(s_start), F(s_getstart), F(no3), F(no3), F(no3) };
static const void *const vt_style[14] = { UNK, F(y_band), F(y_bands), F(no2), F(none3), F(no3), F(no2), F(none3), F(no3), F(no2), F(no5), F(no2) };
static const void *const vt_comp[9] = { UNK, F(c_make), F(no9), F(no8), F(no9), F(no7), F(no4) };
static const void *const vt_load[12] = { UNK, F(l_get), F(no2), F(l_dir), F(no4), F(no2), F(ok2), F(ok2), F(ok3), F(no4) };
static const void *const vt_music[12] = { UNK, F(m_ports), F(no4), F(m_port), F(no3), F(no3), F(no2), F(ok2), F(m_default), F(ok3) };
static const void *const vt_port[20] = { UNK, F(no2), F(no2), F(no2), F(no5), F(no2), F(no2), F(no2), F(ok1), F(t_caps), F(no8), F(ok2), F(no2), F(ok2), F(no4), F(no4), F(ok3), F(no4) };
static const void *const vt_band[6] = { UNK, F(no2), F(ok2), F(ok2) };
/* chord maps have one function of their own, banks two: this serves as either, and nobody calls them */
static const void *const vt_other[5] = { UNK, F(no2), F(no5) };
static Obj *make(int kind)
{
    static const void *const *const vt[] = { vt_perf, vt_load, vt_comp, vt_music, vt_port, vt_style, vt_seg, vt_seg, vt_other, vt_band };
    Obj *o = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *o); if (o) o->vtbl = vt[kind], o->refs = 1, o->kind = kind; return o;
}

HRESULT WINAPI music_create(REFCLSID cls, IUnknown *outer, DWORD ctx, REFIID iid, void **out)
{
    int k = IsEqualGUID(cls, &CLSID_DirectMusicPerformance) ? O_PERF : IsEqualGUID(cls, &CLSID_DirectMusicLoader) ? O_LOADER : IsEqualGUID(cls, &CLSID_DirectMusicComposer) ? O_COMPOSER : -1;
    if (k < 0 || outer) return real_create ? real_create(cls, outer, ctx, iid, out) : REGDB_E_CLASSNOTREG;
    if (!out) return E_POINTER;
    *out = make(k); return *out ? S_OK : E_OUTOFMEMORY;
}
int music_install(HMODULE m, int rate, void (*log)(const char *, ...))
{
    BYTE *b = (BYTE *)m; say = log; if (rate) g_rate = rate > 48000 ? 48000 : rate < 11025 ? 11025 : rate;
    if (!player) { InitializeCriticalSection(&lock); player = mp_new(g_rate, GetTickCount() | 1); if (!player) return 0; }
    IMAGE_NT_HEADERS32 *nt = (IMAGE_NT_HEADERS32 *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew);
    IMAGE_IMPORT_DESCRIPTOR *d = (IMAGE_IMPORT_DESCRIPTOR *)(b + nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress);
    for (; d->Name; d++) { if (lstrcmpiA((char *)b + d->Name, "ole32.dll") || !d->OriginalFirstThunk) continue;
        IMAGE_THUNK_DATA32 *n = (IMAGE_THUNK_DATA32 *)(b + d->OriginalFirstThunk), *t = (IMAGE_THUNK_DATA32 *)(b + d->FirstThunk);
        for (; n->u1.AddressOfData; n++, t++) if (!(n->u1.Ordinal & 0x80000000u) && !strcmp((char *)((IMAGE_IMPORT_BY_NAME *)(b + n->u1.AddressOfData))->Name, "CoCreateInstance")) {
            DWORD old; if (!VirtualProtect(&t->u1.Function, 4, PAGE_READWRITE, &old)) return 0;
            if (t->u1.Function != (DWORD)(DWORD_PTR)music_create) { real_create = (void *)(DWORD_PTR)t->u1.Function; t->u1.Function = (DWORD)(DWORD_PTR)music_create; }
            VirtualProtect(&t->u1.Function, 4, old, &old); return 1; } }
    return 0;
}
