/* music_compare.exe: every piece of the game's music, once by Windows' DirectMusic (recorded from the sound output, every note logged) and once by
 * Ringmaster's player from the same notes; a report on how far apart they are. For Windows only: Wine's DirectMusic can't play this music.
 *   music_compare.exe [-s seconds] [piece ...]        in the game folder; pieces by name, song1-2 or song1 */
#define _WIN32_WINNT 0x0601
#include "../../modules/music/dmusic.c"        /* our own reading of the files, with Windows' General MIDI bank */
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <dsound.h>
#include <stdarg.h>
#include <math.h>
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#include "analyse.h"

static FILE *rep; static char root[MAX_PATH], outdir[MAX_PATH];
static void tell(const char *f, ...) { va_list a; va_start(a, f); vprintf(f, a); va_end(a); fflush(stdout); if (rep) { va_start(a, f); vfprintf(rep, f, a); va_end(a); fflush(rep); } }
static void quiet(const char *f, ...) { (void)f; }

/* ---- recording: what Windows sends to the default output */
static float *rec; static volatile LONG nrec, recording; static int recmax, recrate; static int wine; static HRESULT rechr = S_FALSE; static HANDLE recready;
DEFINE_GUID(FLOATSUB, 3, 0, 0x10, 0x80, 0, 0, 0xaa, 0, 0x38, 0x9b, 0x71);
static DWORD WINAPI recorder(void *u)
{
    IMMDeviceEnumerator *en = NULL; IMMDevice *dev = NULL; IAudioClient *cl = NULL; IAudioCaptureClient *cap = NULL; WAVEFORMATEX *w = NULL; HRESULT hr; (void)u; CoInitializeEx(NULL, COINIT_MULTITHREADED);
    if (FAILED(hr = CoCreateInstance(&CLSID_MMDeviceEnumerator, NULL, CLSCTX_ALL, &IID_IMMDeviceEnumerator, (void **)&en)) || FAILED(hr = IMMDeviceEnumerator_GetDefaultAudioEndpoint(en, wine ? eCapture : eRender, eConsole, &dev)) ||
        FAILED(hr = IMMDevice_Activate(dev, &IID_IAudioClient, CLSCTX_ALL, NULL, (void **)&cl)) || FAILED(hr = IAudioClient_GetMixFormat(cl, &w)) ||
        FAILED(hr = IAudioClient_Initialize(cl, AUDCLNT_SHAREMODE_SHARED, wine ? 0 : AUDCLNT_STREAMFLAGS_LOOPBACK, 10000000, 0, w, NULL)) || FAILED(hr = IAudioClient_GetService(cl, &IID_IAudioCaptureClient, (void **)&cap)) || FAILED(hr = IAudioClient_Start(cl))) { rechr = hr; SetEvent(recready); return 0; }
    int ch = w->nChannels, bits = w->wBitsPerSample, flt = w->wFormatTag == 3 || (w->wFormatTag == WAVE_FORMAT_EXTENSIBLE && IsEqualGUID(&((WAVEFORMATEXTENSIBLE *)w)->SubFormat, &FLOATSUB)); recrate = (int)w->nSamplesPerSec;
    tell("Recording from the default sound output: %d Hz, %d channels, %d bits%s\n", recrate, ch, bits, flt ? " float" : ""); if (!(flt && bits == 32) && !(!flt && (bits == 16 || bits == 32))) { rechr = E_NOTIMPL; SetEvent(recready); return 0; }
    rechr = S_OK; SetEvent(recready);
    for (;;) {
        UINT32 pk = 0, n; BYTE *d; DWORD fl; Sleep(5);
        while (SUCCEEDED(IAudioCaptureClient_GetNextPacketSize(cap, &pk)) && pk) {
            if (FAILED(IAudioCaptureClient_GetBuffer(cap, &d, &n, &fl, NULL, NULL))) break;
            if (recording) for (UINT32 i = 0; i < n && nrec < recmax; i++) { for (int c = 0; c < 2; c++) { int k = (int)i * ch + (ch > 1 ? c : 0); rec[2 * nrec + c] = fl & AUDCLNT_BUFFERFLAGS_SILENT ? 0 : flt ? ((float *)d)[k] : bits == 16 ? ((short *)d)[k] / 32768.0f : ((int *)d)[k] / 2147483648.0f; } nrec++; }
            IAudioCaptureClient_ReleaseBuffer(cap, n);
        }
    }
}
/* sound that is always on (silence, or the test tone): without any, Windows records nothing at all */
static volatile LONG tone;
static DWORD WINAPI keepalive(void *u)
{
    static short b[8][2 * 441]; WAVEHDR h[8]; HWAVEOUT o; HANDLE ev = CreateEventA(NULL, FALSE, FALSE, NULL); WAVEFORMATEX f = { WAVE_FORMAT_PCM, 2, 44100, 176400, 4, 16, 0 }; double ph = 0; (void)u;
    if (waveOutOpen(&o, WAVE_MAPPER, &f, (DWORD_PTR)ev, 0, CALLBACK_EVENT)) return 0;
    for (int i = 0; i < 8; i++) { memset(&h[i], 0, sizeof h[i]); h[i].lpData = (char *)b[i]; h[i].dwBufferLength = 1764; waveOutPrepareHeader(o, &h[i], sizeof h[i]); h[i].dwFlags |= WHDR_DONE; }
    for (;;) { for (int i = 0; i < 8; i++) if (h[i].dwFlags & WHDR_DONE) { for (int k = 0; k < 441; k++) { short v = tone ? (short)(8192 * sin(ph)) : 0; ph += 2 * M_PI * 1000 / 44100; b[i][2 * k] = b[i][2 * k + 1] = v; } h[i].dwFlags &= ~WHDR_DONE; waveOutWrite(o, &h[i], sizeof h[i]); } WaitForSingleObject(ev, 100); }
}

/* ---- the tool in DirectMusic's stream of messages: writes down each and lets it go on */
static Log lg; static CRITICAL_SECTION lgl; static volatile LONG logging, other[64]; static MUSIC_TIME t0; static int havet0;
static HRESULT WINAPI tool_query(IDirectMusicTool *t, REFIID iid, void **o) { if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IDirectMusicTool)) { *o = t; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static ULONG WINAPI tool_ref(IDirectMusicTool *t) { (void)t; return 1; }
static HRESULT WINAPI tool_init(IDirectMusicTool *t, IDirectMusicGraph *g) { (void)t; (void)g; return S_OK; }
static HRESULT WINAPI tool_when(IDirectMusicTool *t, DWORD *d) { (void)t; *d = DMUS_PMSGF_TOOL_IMMEDIATE; return S_OK; }
static HRESULT WINAPI tool_count(IDirectMusicTool *t, DWORD *n) { (void)t; *n = 0; return S_OK; }     /* 0: every kind */
static HRESULT WINAPI tool_types(IDirectMusicTool *t, DWORD **p, DWORD n) { (void)t; (void)p; (void)n; return S_OK; }
static HRESULT WINAPI tool_see(IDirectMusicTool *t, IDirectMusicPerformance *p, DMUS_PMSG *m)
{
    (void)t; (void)p; EnterCriticalSection(&lgl);
    if (logging) { LogEv e = { .kind = -1, .ch = (int)m->dwPChannel, .t = m->mtTime };
        switch (m->dwType) {
        case DMUS_PMSGT_NOTE: { DMUS_NOTE_PMSG *n = (void *)m; e.kind = L_NOTE; e.dur = n->mtDuration; e.key = n->bMidiValue; e.vel = n->bVelocity; e.value = n->wMusicValue; e.flags = n->bFlags; break; }
        case DMUS_PMSGT_CURVE: { DMUS_CURVE_PMSG *c = (void *)m; e.kind = L_CURVE; e.dur = c->mtDuration; e.a = c->nStartValue; e.b = c->nEndValue; e.type = c->bType; e.shape = c->bCurveShape; e.c = c->bCCData; e.flags = c->bFlags; break; }
        case DMUS_PMSGT_MIDI: { DMUS_MIDI_PMSG *c = (void *)m; e.kind = L_CONTROL; e.a = c->bStatus; e.b = c->bByte1; e.c = c->bByte2; break; }
        case DMUS_PMSGT_PATCH: { DMUS_PATCH_PMSG *c = (void *)m; e.kind = L_PATCH; e.a = c->byInstrument; e.b = c->byMSB; e.c = c->byLSB; break; }
        case DMUS_PMSGT_TEMPO: { DMUS_TEMPO_PMSG *c = (void *)m; e.kind = L_TEMPO; e.tempo = c->dblTempo; break; }
        default: if (m->dwType < 64) other[m->dwType]++; }
        if (e.kind >= 0) log_add(&lg, e); }
    LeaveCriticalSection(&lgl);
    if (!m->pGraph || FAILED(IDirectMusicGraph_StampPMsg(m->pGraph, m))) return DMUS_S_FREE;
    return DMUS_S_REQUEUE;
}
static IDirectMusicToolVtbl tool_vt = { tool_query, tool_ref, tool_ref, tool_init, tool_when, tool_count, tool_types, tool_see }; static IDirectMusicTool tool = { &tool_vt };

/* ---- DirectMusic, set up as the game does it */
static IDirectMusicPerformance *perf; static IDirectMusic *dm; static IDirectMusicPort *port; static IDirectMusicLoader *ldr; static IDirectMusicComposer *cmp_; static IDirectSound *ds; static IDirectMusicGraph *graph;
#define TRY(x) do { hr = (x); if (FAILED(hr)) { tell("  %s failed: 0x%08lx\n", #x, (unsigned long)hr); return 0; } } while (0)
static int dm_open(int hz)
{
    HRESULT hr; DMUS_PORTPARAMS7 p; GUID g; HWND w = GetConsoleWindow(); if (!w) w = GetDesktopWindow();
    TRY(CoCreateInstance(&CLSID_DirectMusicPerformance, NULL, CLSCTX_INPROC, &IID_IDirectMusicPerformance, (void **)&perf)); TRY(CoCreateInstance(&CLSID_DirectMusicLoader, NULL, CLSCTX_INPROC, &IID_IDirectMusicLoader, (void **)&ldr));
    TRY(CoCreateInstance(&CLSID_DirectMusicComposer, NULL, CLSCTX_INPROC, &IID_IDirectMusicComposer, (void **)&cmp_)); TRY(CoCreateInstance(&CLSID_DirectSound, NULL, CLSCTX_INPROC, &IID_IDirectSound, (void **)&ds)); TRY(IDirectSound_Initialize(ds, NULL));
    TRY(IDirectSound_SetCooperativeLevel(ds, w, DSSCL_PRIORITY)); dm = NULL; TRY(IDirectMusicPerformance_Init(perf, &dm, ds, w)); TRY(IDirectMusic_GetDefaultPort(dm, &g));
    memset(&p, 0, sizeof p); p.dwSize = sizeof p; p.dwValidParams = DMUS_PORTPARAMS_CHANNELGROUPS | (hz ? DMUS_PORTPARAMS_SAMPLERATE : 0); p.dwChannelGroups = 1; p.dwSampleRate = hz; TRY(IDirectMusic_CreatePort(dm, &g, (void *)&p, &port, NULL));
    tell("DirectMusic's synthesizer: %lu Hz, %lu voices, effects %lx\n", p.dwSampleRate, p.dwVoices, p.dwEffectFlags); TRY(IDirectMusicPort_Activate(port, TRUE)); TRY(IDirectMusicPerformance_AddPort(perf, port)); TRY(IDirectMusicPerformance_AssignPChannelBlock(perf, 0, port, 1));
    TRY(CoCreateInstance(&CLSID_DirectMusicGraph, NULL, CLSCTX_INPROC, &IID_IDirectMusicGraph, (void **)&graph)); TRY(IDirectMusicGraph_InsertTool(graph, &tool, NULL, 0, 0)); TRY(IDirectMusicPerformance_SetGraph(perf, graph)); return 1;
}
static HRESULT get(const char *dir, const char *file, const GUID *cls, const GUID *iid, void **o)
{
    DMUS_OBJECTDESC d; memset(&d, 0, sizeof d); d.dwSize = sizeof d; d.dwValidData = DMUS_OBJ_CLASS | DMUS_OBJ_FILENAME | DMUS_OBJ_FULLPATH; d.guidClass = *cls; char p[2 * MAX_PATH]; snprintf(p, sizeof p, "%s\\%s", dir, file); MultiByteToWideChar(CP_ACP, 0, p, -1, d.wszFileName, MAX_PATH); return IDirectMusicLoader_GetObject(ldr, &d, iid, o);
}
static int first(const char *dir, const char *pat, char *name) { char p[MAX_PATH + 20]; WIN32_FIND_DATAA f; snprintf(p, sizeof p, "%s\\%s", dir, pat); HANDLE h = FindFirstFileA(p, &f); if (h == INVALID_HANDLE_VALUE) return 0; strcpy(name, f.cFileName); FindClose(h); return 1; }

/* one piece by DirectMusic: seconds of music, then a stop and 1.5 s more */
static int perform(const char *dir, const char *sty, double secs)
{
    HRESULT hr; IDirectMusicStyle *s; IDirectMusicSegment *t, *q; IDirectMusicChordMap *c; IDirectMusicCollection *b = NULL; WCHAR wd[MAX_PATH]; char f[MAX_PATH];
    MultiByteToWideChar(CP_ACP, 0, dir, -1, wd, MAX_PATH); IDirectMusicLoader_ClearCache(ldr, &GUID_DirectMusicAllTypes); TRY(IDirectMusicLoader_SetSearchDirectory(ldr, &GUID_DirectMusicAllTypes, wd, TRUE));
    if (!first(dir, "*.tpl", f)) { tell("  no template\n"); return 0; } TRY(get(dir, f, &CLSID_DirectMusicSegment, &IID_IDirectMusicSegment, (void **)&t)); if (!first(dir, "*.cdm", f)) { tell("  no chord map\n"); return 0; } TRY(get(dir, f, &CLSID_DirectMusicChordMap, &IID_IDirectMusicChordMap, (void **)&c));
    if (first(dir, "*.dls", f)) { hr = get(dir, f, &CLSID_DirectMusicCollection, &IID_IDirectMusicCollection, (void **)&b); if (FAILED(hr)) { tell("  bank %s: 0x%08lx\n", f, (unsigned long)hr); b = NULL; } }
    TRY(get(dir, sty, &CLSID_DirectMusicStyle, &IID_IDirectMusicStyle, (void **)&s)); TRY(IDirectMusicComposer_ComposeSegmentFromTemplate(cmp_, s, t, 0, c, &q)); if (hr != S_OK) tell("  composing: 0x%08lx\n", (unsigned long)hr);
    IDirectMusicSegment_SetRepeats(q, 999); if (b) IDirectMusicSegment_SetParam(q, &GUID_ConnectToDLSCollection, 0xFFFFFFFF, 0, 0, b); hr = IDirectMusicSegment_SetParam(q, &GUID_Download, 0xFFFFFFFF, 0, 0, perf); if (hr != S_OK) tell("  download: 0x%08lx\n", (unsigned long)hr);
    EnterCriticalSection(&lgl); lg.n = 0; logging = 1; LeaveCriticalSection(&lgl); nrec = 0; recording = 1; Sleep(300);
    IDirectMusicSegmentState *st = NULL; TRY(IDirectMusicPerformance_PlaySegment(perf, q, 0, 0, &st)); t0 = 0; havet0 = st && SUCCEEDED(IDirectMusicSegmentState_GetStartTime(st, &t0));
    Sleep((DWORD)(secs * 1000)); IDirectMusicPerformance_Stop(perf, NULL, NULL, 0, 0); Sleep(1500); recording = 0; logging = 0;
    IDirectMusicSegment_SetParam(q, &GUID_Unload, 0xFFFFFFFF, 0, 0, perf); if (st) IDirectMusicSegmentState_Release(st); IDirectMusicSegment_Release(q); IDirectMusicStyle_Release(s); IDirectMusicChordMap_Release(c); IDirectMusicSegment_Release(t); if (b) IDirectMusicCollection_Release(b); return 1;
}

/* ---- files */
static void wav16(const char *f, const int16_t *s, int frames) { FILE *o = fopen(f, "wb"); if (!o) return; DWORD h[11] = { 0x46464952, 36 + frames * 4, 0x45564157, 0x20746d66, 16, 0x00020001, 44100, 176400, 0x00100004, 0x61746164, frames * 4 }; fwrite(h, 4, 11, o); fwrite(s, 4, frames, o); fclose(o); }
/* small copy for sending: 22 kHz stereo to mono, 4 bits a sample (IMA ADPCM) */
static void small(const char *f, const int16_t *s, int frames)
{
    static const int st[89] = { 7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767 }; static const int ix[8] = { -1, -1, -1, -1, 2, 4, 6, 8 };
    enum { BL = 512, SPB = (BL - 4) * 2 + 1 }; int n = frames / 2, blocks = n / SPB, idx = 0; FILE *o = fopen(f, "wb"); if (!o) return; DWORD len = blocks * BL; WORD sp = SPB, ex = 2; DWORD fact = blocks * SPB, h[] = { 0x46464952, 52 + len, 0x45564157, 0x20746d66, 20, 0x00010011, 22050, 22050 * BL / SPB, 0x00040000 | BL }; fwrite(h, 4, 9, o); fwrite(&ex, 2, 1, o); fwrite(&sp, 2, 1, o); fwrite("fact\4\0\0\0", 1, 8, o); fwrite(&fact, 4, 1, o); fwrite("data", 1, 4, o); fwrite(&len, 4, 1, o);
#define SM(i) ((s[4 * (i)] + s[4 * (i) + 1] + s[4 * (i) + 2] + s[4 * (i) + 3]) / 4)
    for (int b = 0; b < blocks; b++) { BYTE q[BL] = { 0 }; int p = SM(b * SPB); q[0] = (BYTE)p; q[1] = (BYTE)(p >> 8); q[2] = (BYTE)idx; for (int k = 0; k < SPB - 1; k++) { int d = SM(b * SPB + 1 + k) - p, c = 0, z = st[idx], v = z >> 3; if (d < 0) c = 8, d = -d; if (d >= z) c |= 4, d -= z, v += z; if (d >= z >> 1) c |= 2, d -= z >> 1, v += z >> 1; if (d >= z >> 2) c |= 1, v += z >> 2; p += c & 8 ? -v : v; p = p > 32767 ? 32767 : p < -32768 ? -32768 : p; idx += ix[c & 7]; idx = idx < 0 ? 0 : idx > 88 ? 88 : idx; q[4 + k / 2] |= (BYTE)(c << (k & 1 ? 4 : 0)); } fwrite(q, 1, BL, o); }
    fclose(o);
}
/* one zip of everything in `dir`, not packed any tighter (the sound already is) */
static DWORD crc(const BYTE *b, DWORD n) { static DWORD t[256]; if (!t[1]) for (DWORD i = 0; i < 256; i++) { DWORD c = i; for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320 ^ c >> 1 : c >> 1; t[i] = c; } DWORD c = ~0u; while (n--) c = t[(c ^ *b++) & 255] ^ c >> 8; return ~c; }
static void zip(const char *dir, const char *out)
{
    char p[2 * MAX_PATH]; WIN32_FIND_DATAA f; FILE *o = fopen(out, "wb"); BYTE *cd = malloc(1 << 18); DWORD at = 0, n = 0, cl = 0; if (!o) return; snprintf(p, sizeof p, "%s\\*", dir); HANDLE h = FindFirstFileA(p, &f);
    if (h != INVALID_HANDLE_VALUE) do { if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue; snprintf(p, sizeof p, "%s\\%s", dir, f.cFileName); long len; BYTE *d = slurp(p, &len); if (!d) continue; WORD nl = (WORD)strlen(f.cFileName); BYTE x[46] = { 'P', 'K', 1, 2, 20, 0, 20, 0, 0, 0, 0, 0, 0, 0, 0x21, 0x5D }; DWORD c = crc(d, len); memcpy(x + 16, &c, 4); memcpy(x + 20, &len, 4); memcpy(x + 24, &len, 4); memcpy(x + 28, &nl, 2); memcpy(x + 42, &at, 4);
        BYTE y[30] = { 'P', 'K', 3, 4 }; memcpy(y + 4, x + 6, 26); fwrite(y, 1, 30, o); fwrite(f.cFileName, 1, nl, o); fwrite(d, 1, len, o); at += 30 + nl + len; memcpy(cd + cl, x, 46); memcpy(cd + cl + 46, f.cFileName, nl); cl += 46 + nl; n++; free(d); } while (n < 1000 && FindNextFileA(h, &f));
    FindClose(h); BYTE e[22] = { 'P', 'K', 5, 6 }; WORD k = (WORD)n; memcpy(e + 8, &k, 2); memcpy(e + 10, &k, 2); memcpy(e + 12, &cl, 4); memcpy(e + 16, &at, 4); fwrite(cd, 1, cl, o); fwrite(e, 1, 22, o); fclose(o); free(cd);
}
static void save_log(const char *f, const char *name, const Log *l, double tempo)
{
    static const char *const k[] = { "note", "curve", "control", "patch", "tempo" }; FILE *o = fopen(f, "w"); if (!o) return; fprintf(o, "# %s, tempo %.3f, first message counted from tick %ld\nkind,channel,tick,length,key,velocity,written,type,shape,controller,from,to,flags\n", name, tempo, (long)t0);
    for (int i = 0; i < l->n; i++) { const LogEv *e = &l->e[i]; if (e->kind == L_NOTE) fprintf(o, "note,%d,%d,%d,%d,%d,%04x,,,,,,%d\n", e->ch, e->t, e->dur, e->key, e->vel, e->value, e->flags); else if (e->kind == L_CURVE) fprintf(o, "curve,%d,%d,%d,,,,%d,%d,%d,%d,%d,%d\n", e->ch, e->t, e->dur, e->type, e->shape, e->c, e->a, e->b, e->flags); else if (e->kind == L_TEMPO) fprintf(o, "tempo,,%d,,%.4f\n", e->t, e->tempo); else fprintf(o, "%s,%d,%d,,%d,%d,%d\n", k[e->kind], e->ch, e->t, e->a, e->b, e->c); }
    fclose(o);
}

static int finish(int code) { printf("\nPress Enter to close this window.\n"); getchar(); return code; }
typedef struct { char dir[40], sty[60]; } Piece_; static Piece_ list[128]; static int nlist;
static int byname(const void *a, const void *b) { const Piece_ *x = a, *y = b; int c = lstrcmpiA(x->dir, y->dir); return c ? c : lstrcmpiA(x->sty, y->sty); }
int main(int argc, char **argv)
{
    double secs = 30; int na = 0, stand_in = 0; char *want[64], p[2 * MAX_PATH];
    for (int i = 1; i < argc; i++) if (!strcmp(argv[i], "-s") && i + 1 < argc) secs = atof(argv[++i]); else if (!strcmp(argv[i], "--ours")) stand_in = 1; else if (!strcmp(argv[i], "--wine")) wine = 1; else if (na < 64) want[na++] = argv[i];
    if (secs < 5) secs = 5; if (secs > 120) secs = 120;
    GetModuleFileNameA(NULL, root, MAX_PATH); *strrchr(root, '\\') = 0; snprintf(p, sizeof p, "%s\\Music", root); if (GetFileAttributesA(p) == INVALID_FILE_ATTRIBUTES) { GetCurrentDirectoryA(MAX_PATH, root); snprintf(p, sizeof p, "%s\\Music", root); }
    printf("Music comparison for Ringmaster\n\n"); if (GetFileAttributesA(p) == INVALID_FILE_ATTRIBUTES) { printf("There's no Music folder here. Put this program into the game's folder (where client.exe is) and start it there.\n"); return finish(1); }
    if (GetProcAddress(GetModuleHandleA("ntdll.dll"), "wine_get_version") && !stand_in && !wine) { printf("This needs Windows: Wine and Proton can't play the music the original way.\n"); return finish(1); }
    snprintf(outdir, sizeof outdir, "%s\\music_compare", root); CreateDirectoryA(outdir, NULL); snprintf(p, sizeof p, "%s\\wav", outdir); CreateDirectoryA(p, NULL); snprintf(p, sizeof p, "%s\\send", outdir); CreateDirectoryA(p, NULL); snprintf(p, sizeof p, "%s\\send\\report.txt", outdir); rep = fopen(p, "w");
    WIN32_FIND_DATAA f, g; snprintf(p, sizeof p, "%s\\Music\\*", root); HANDLE h = FindFirstFileA(p, &f), k; if (h != INVALID_HANDLE_VALUE) do { if (f.cFileName[0] == '.' || !(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue; snprintf(p, sizeof p, "%s\\Music\\%s\\*.sty", root, f.cFileName); k = FindFirstFileA(p, &g);
        if (k != INVALID_HANDLE_VALUE) { do { int ok = !na; char b[60]; lstrcpynA(b, g.cFileName, 56); *strrchr(b, '.') = 0; for (int i = 0; i < na; i++) ok |= !lstrcmpiA(want[i], b) || !lstrcmpiA(want[i], f.cFileName); if (ok && nlist < 128) { lstrcpynA(list[nlist].dir, f.cFileName, 40); lstrcpynA(list[nlist++].sty, g.cFileName, 60); } } while (FindNextFileA(k, &g)); FindClose(k); } } while (FindNextFileA(h, &f)); FindClose(h);
    qsort(list, nlist, sizeof *list, byname); if (!nlist) { printf("No music found by that name.\n"); return finish(1); }
    CoInitializeEx(NULL, COINIT_MULTITHREADED); say = quiet; InitializeCriticalSection(&lock); InitializeCriticalSection(&lgl); recmax = (int)((secs + 6) * 192000); rec = malloc((size_t)recmax * 8); recready = CreateEventA(NULL, TRUE, FALSE, NULL); if (!rec) return finish(1);
    printf("%d pieces, %.0f seconds each: about %.0f minutes. Please play no other sound, leave the volume alone, and don't start the game.\nYou'll hear the music while it is recorded.\n\n", nlist, secs, nlist * (secs + 4) / 60 + 0.5);
    CloseHandle(CreateThread(NULL, 0, keepalive, NULL, 0, NULL)); CloseHandle(CreateThread(NULL, 0, recorder, NULL, 0, NULL)); WaitForSingleObject(recready, 8000); if (rechr != S_OK) { tell("Can't record from the sound output: 0x%08lx\n", (unsigned long)rechr); if (!stand_in) return finish(1); recrate = 44100; }
    /* the way from a program's sound to the recording: a tone of known loudness */
    double path = 1; if (!stand_in) { double e = 0, before = -1; Sleep(500); tone = 1; Sleep(1500);
        for (int q = 0; q < 8 && fabs(e - before) > 0.01 * e + 1e-6; q++) { before = q ? e : -1; nrec = 0; recording = 1; Sleep(600); recording = 0; Sleep(20); e = 0; for (int i = 0; i < 2 * nrec; i++) e += rec[i] * rec[i]; e = nrec ? sqrt(e / nrec) * 32768 / 8192 : 0; }
        tone = 0; tell("Test tone: recorded at %.1f dB of what was played\n", 20 * log10(e + 1e-9));
        if (e < 0.003) { tell("Nothing arrives in the recording. Is the sound output muted, or is the volume at 0?\n"); return finish(1); } path = e; Sleep(300); if (!dm_open(44100)) return finish(1); }
    tell("\n%-14s %6s %6s %8s %8s %6s  %s\n", "piece", "alike", "tone", "loudness", "waveform", "notes", "patterns taken"); tell("%-14s %6s %6s %8s %8s %6s\n", "", "%", "dB", "dB", "0..1", "wrong"); int done = 0;
    for (int i = 0; i < nlist; i++) {
        char dir[MAX_PATH + 60], name[60], tn[MAX_PATH]; snprintf(dir, sizeof dir, "%s\\Music\\%s", root, list[i].dir); lstrcpynA(name, list[i].sty, 56); *strrchr(name, '.') = 0; printf("  %d of %d: %s ...\r", i + 1, nlist, name);
        char d2[MAX_PATH + 62]; snprintf(d2, sizeof d2, "%s\\", dir); snprintf(p, sizeof p, "%s%s", d2, list[i].sty); MStyle *s = load_style(d2, p); MTemplate t; long n = 0; uint8_t *b = NULL; if (first(dir, "*.tpl", tn)) { snprintf(p, sizeof p, "%s%s", d2, tn); b = slurp(p, &n); }
        if (!s || !b || !mtemplate_parse(b, n, &t)) { tell("%-14s not readable\n", name); free(b); continue; } free(b);
        int fr = (int)((secs + 1.5) * CMP_RATE); int16_t *ours = calloc(fr, 4), *al = calloc(fr, 4); Result r; memset(&r, 0, sizeof r); if (!ours || !al) return finish(1);
        if (stand_in) { extern void selftest_log(MStyle *, const MTemplate *, double, Log *); lg.n = 0; selftest_log(s, &t, secs, &lg); replay(s, &lg, -1, secs * CMP_RATE, 0, ours, fr); nrec = fr; for (int q = 0; q < 2 * fr; q++) rec[q] = ours[q] / 32768.0f * 0.7f; t0 = 0; havet0 = 1; }
        else { if (!perform(dir, list[i].sty, secs)) { tell("%-14s DirectMusic didn't play it\n", name); continue; } EnterCriticalSection(&lgl); if (!havet0) { t0 = 0x7FFFFFFF; for (int q = 0; q < lg.n; q++) if (lg.e[q].t < t0) t0 = lg.e[q].t; } for (int q = 0; q < lg.n; q++) lg.e[q].t -= t0; LeaveCriticalSection(&lgl); for (int q = 0; q < 2 * nrec; q++) rec[q] /= (float)path; }
        double end = secs * s->tempo / 60 * MTICKS; int m = 0; for (int q = 0; q < lg.n; q++) if (lg.e[q].t < end) { LogEv e = lg.e[q]; if (e.kind == L_NOTE && e.t + e.dur > end) e.dur = (int32_t)(end - e.t); lg.e[m++] = e; }
        snprintf(p, sizeof p, "%s\\send\\%s notes.csv", outdir, name); save_log(p, name, &lg, s->tempo); lg.n = m;        /* what comes after the stop was planned, not played */
        snprintf(p, sizeof p, "%s\\send\\%s.txt", outdir, name); FILE *o = fopen(p, "w"); if (!o) o = tmpfile(); fprintf(o, "%s\n\n", name); check_notes(s, &t, &lg, secs, &r, o); compare(s, &lg, rec, nrec, recrate, secs, ours, al, fr, &r, o); fclose(o);
        snprintf(p, sizeof p, "%s\\wav\\%s 1 DirectMusic.wav", outdir, name); wav16(p, al, fr); snprintf(p, sizeof p, "%s\\wav\\%s 2 Ringmaster.wav", outdir, name); wav16(p, ours, fr); snprintf(p, sizeof p, "%s\\send\\%s DirectMusic.wav", outdir, name); small(p, al, fr);
        char ord[120] = ""; for (int q = 0; q < r.blocks && q < 20; q++) snprintf(ord + strlen(ord), 6, " %d", r.order[q]); tell("%-14s %6.0f %6.1f %+8.1f %8.3f %6d %s\n", name, r.match, r.dist, r.gain, r.corr, r.foreign + r.missing + r.odd, ord); free(ours); free(al); LOCK; mstyle_free(s); UNLOCK; done++;
    }
    for (int i = 0; i < 64; i++) if (other[i]) tell("other messages of type %d: %ld\n", i, other[i]);
    if (perf) { IDirectMusicPerformance_Stop(perf, NULL, NULL, 0, 0); IDirectMusicPerformance_CloseDown(perf); }
    tell("\n%d of %d pieces compared.\n", done, nlist); if (rep) fclose(rep); rep = NULL; char z[MAX_PATH + 40]; snprintf(p, sizeof p, "%s\\send", outdir); snprintf(z, sizeof z, "%s\\send_to_claude.zip", outdir); zip(p, z);
    printf("\nDone. To send: %s\nThe full recordings, for your own ears, are in %s\\wav\n", z, outdir); return finish(0);
}
