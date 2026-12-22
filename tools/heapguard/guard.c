/* Test tool: finds writes and reads outside a memory block, and use after free, in the game and its modules.
   guard.dll replaces the heap functions of every module in the game folder: each block ends against a page that can't
   be touched, and freed blocks stay untouchable, so the faulty instruction itself crashes. guardrun.exe starts the
   game with it. Slow and memory hungry; for Wine or Windows.
     i686-w64-mingw32-gcc -O1 -shared -o guard.dll guard.c && i686-w64-mingw32-gcc -O1 -o guardrun.exe guardrun.c
     guardrun.exe CLIENT.EXE <the game's arguments>      -> guard.log */
#include <windows.h>
#include <winternl.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
typedef struct { uint8_t *base, *p; SIZE_T n, pages; DWORD freed; void *by[6], *fby[6]; } Blk;
#define MAXB (1 << 20)
static Blk *g_b; static LONG g_nb; static uint32_t *g_map;      /* page -> block + 1 */
static CRITICAL_SECTION g_cs; static char g_dir[MAX_PATH]; static FILE *g_log; static int g_align = 4; static SIZE_T g_live;
static void where(void *a, char *o, int n)
{
    HMODULE m = NULL; char f[MAX_PATH] = "?"; if (GetModuleHandleExA(6, (LPCSTR)a, &m)) GetModuleFileNameA(m, f, sizeof f);
    char *s = strrchr(f, '\\'); snprintf(o, n, "%s+%lx", s ? s + 1 : f, (unsigned long)((uintptr_t)a - (uintptr_t)m));
}
static int g_first = 1;
static void stack_of(void **by, void *ret, void *frame) { (void)frame; memset(by, 0, 24); by[0] = ret; uint32_t *sp = (uint32_t *)__builtin_frame_address(0); int k = 1;
    for (int i = 0; i < 160 && k < 6; i++) { uint32_t v = sp[i]; if (((v >= 0x20001000 && v < 0x200fd000) || (v >= 0x1ca1000 && v < 0x1d36000)) && (void *)(uintptr_t)v != ret) by[k++] = (void *)(uintptr_t)v; } }
static void *galloc(SIZE_T n, int zero, void *ret)
{
    SIZE_T r = (n + g_align - 1) & ~(SIZE_T)(g_align - 1); if (!r) r = g_align;
    SIZE_T pg = (r + 4095) >> 12; uint8_t *b = VirtualAlloc(NULL, (pg + 1) << 12, MEM_RESERVE, PAGE_NOACCESS);
    if (!b || !VirtualAlloc(b, pg << 12, MEM_COMMIT, PAGE_READWRITE)) return NULL;
    uint8_t *p = b + (pg << 12) - r; if (!zero) memset(p, 0xCD, r);
    EnterCriticalSection(&g_cs); LONG i = g_nb < MAXB ? g_nb++ : -1;
    if (i >= 0) { g_b[i].base = b; g_b[i].p = p; g_b[i].n = n; g_b[i].pages = pg; stack_of(g_b[i].by, ret, 0); for (SIZE_T k = 0; k <= pg; k++) g_map[((uintptr_t)b >> 12) + k] = i + 1; }
    LeaveCriticalSection(&g_cs); return p;
}
static Blk *find(const void *p) { uint32_t i = g_map[(uintptr_t)p >> 12]; return i ? &g_b[i - 1] : NULL; }
static int gfree(void *p, void *ret)
{
    Blk *b = find(p); if (!b) return 0;
    if (b->freed || b->p != p) { char w[80], w2[80]; where(ret, w, 80); where(b->by[0], w2, 80); fprintf(g_log, "BAD FREE of %p (%s) by %s, block of %lu made by %s\n", p, b->freed ? "freed before" : "not the start", w, (unsigned long)b->n, w2); fflush(g_log); return 1; }
    b->freed = 1; stack_of(b->fby, ret, 0);
    VirtualFree(b->base, b->pages << 12, MEM_DECOMMIT); return 1;      /* address stays reserved: use after free crashes */
}
static BOOL (WINAPI *r_HeapFree)(HANDLE, DWORD, LPVOID); static LPVOID (WINAPI *r_ReAlloc)(HANDLE, DWORD, LPVOID, SIZE_T); static SIZE_T (WINAPI *r_Size)(HANDLE, DWORD, LPCVOID);
static void (__cdecl *r_free)(void *); static void *(__cdecl *r_realloc)(void *, size_t);
static LPVOID WINAPI h_Alloc(HANDLE h, DWORD f, SIZE_T n) { (void)h; return galloc(n, f & HEAP_ZERO_MEMORY, __builtin_return_address(0)); }
static BOOL WINAPI h_Free(HANDLE h, DWORD f, LPVOID p) { if (!p) return TRUE; return gfree(p, __builtin_return_address(0)) ? TRUE : r_HeapFree(h, f, p); }
static LPVOID WINAPI h_ReAlloc(HANDLE h, DWORD f, LPVOID p, SIZE_T n)
{
    Blk *b = find(p); if (!b) return r_ReAlloc(h, f, p, n);
    if (f & HEAP_REALLOC_IN_PLACE_ONLY) return n <= b->n ? p : NULL;
    void *q = galloc(n, f & HEAP_ZERO_MEMORY, __builtin_return_address(0)); if (q) { memcpy(q, p, n < b->n ? n : b->n); gfree(p, __builtin_return_address(0)); } return q;
}
static SIZE_T WINAPI h_Size(HANDLE h, DWORD f, LPCVOID p) { Blk *b = find(p); return b ? b->n : r_Size(h, f, p); }
static void *__cdecl c_malloc(size_t n) { return galloc(n, 0, __builtin_return_address(0)); }
static void *__cdecl c_calloc(size_t a, size_t n) { return galloc(a * n, 1, __builtin_return_address(0)); }
static void __cdecl c_free(void *p) { if (p && !gfree(p, __builtin_return_address(0))) r_free(p); }
static void *__cdecl c_realloc(void *p, size_t n) { if (!p) return galloc(n, 0, __builtin_return_address(0)); Blk *b = find(p); if (!b) return r_realloc(p, n); void *q = galloc(n, 0, __builtin_return_address(0)); if (q) { memcpy(q, p, n < b->n ? n : b->n); gfree(p, __builtin_return_address(0)); } return q; }
static const struct { const char *n; void *f; } H[] = { { "HeapAlloc", h_Alloc }, { "HeapFree", h_Free }, { "HeapReAlloc", h_ReAlloc }, { "HeapSize", h_Size }, { "malloc", c_malloc }, { "calloc", c_calloc }, { "free", c_free }, { "realloc", c_realloc } };
static void hook(BYTE *m)
{
    char f[MAX_PATH]; if (!GetModuleFileNameA((HMODULE)m, f, sizeof f)) return;
    char base[MAX_PATH]; strcpy(base, f); char *s = strrchr(base, '\\'); if (s) *s = 0;
    const char *nm = strrchr(f, '\\'); int ours = !lstrcmpiA(base, g_dir) || (m == (BYTE *)0x20000000) || (m == (BYTE *)0x10000000)
        || (nm && (!strncasecmp(nm + 1, "dm", 2) || !strncasecmp(nm + 1, "dsound", 6)));      /* Wine's own DirectMusic and DirectSound too */
    if (!ours || (nm && !lstrcmpiA(nm + 1, "guard.dll"))) return;
    IMAGE_NT_HEADERS *nt = (void *)(m + ((IMAGE_DOS_HEADER *)m)->e_lfanew); DWORD va = nt->OptionalHeader.DataDirectory[1].VirtualAddress; int n = 0; if (!va) return;
    for (IMAGE_IMPORT_DESCRIPTOR *d = (void *)(m + va); d->Name; d++) { if (!d->OriginalFirstThunk) continue;
        IMAGE_THUNK_DATA *o = (void *)(m + d->OriginalFirstThunk), *t = (void *)(m + d->FirstThunk);
        for (; o->u1.AddressOfData; o++, t++) { if (IMAGE_SNAP_BY_ORDINAL(o->u1.Ordinal)) continue; const char *in = (char *)((IMAGE_IMPORT_BY_NAME *)(m + o->u1.AddressOfData))->Name;
            for (unsigned k = 0; k < sizeof H / sizeof *H; k++) if (!strcmp(in, H[k].n)) { DWORD p; VirtualProtect(&t->u1.Function, 4, PAGE_READWRITE, &p); t->u1.Function = (DWORD_PTR)H[k].f; VirtualProtect(&t->u1.Function, 4, p, &p); n++; } } }
    fprintf(g_log, "guarding %s at %p: %d functions\n", f, m, n); fflush(g_log);
}
static LONG WINAPI fault(EXCEPTION_POINTERS *e)
{
    if (e->ExceptionRecord->ExceptionCode != EXCEPTION_ACCESS_VIOLATION) return EXCEPTION_CONTINUE_SEARCH;
    static int c; if (c++ > 5) return EXCEPTION_CONTINUE_SEARCH;
    uint8_t *a = (void *)e->ExceptionRecord->ExceptionInformation[1]; char w[80]; where(e->ExceptionRecord->ExceptionAddress, w, 80);
    fprintf(g_log, "FAULT at %s (%p), %s %p\n", w, e->ExceptionRecord->ExceptionAddress, e->ExceptionRecord->ExceptionInformation[0] ? "writing" : "reading", a);
    CONTEXT *x = e->ContextRecord; fprintf(g_log, "  eax %08lx ebx %08lx ecx %08lx edx %08lx esi %08lx edi %08lx ebp %08lx esp %08lx\n", x->Eax, x->Ebx, x->Ecx, x->Edx, x->Esi, x->Edi, x->Ebp, x->Esp);
    Blk *b = find(a); if (b) { fprintf(g_log, "  block of %lu bytes at %p, offset %ld%s\n", (unsigned long)b->n, b->p, (long)(a - b->p), b->freed ? ", FREED" : ""); for (int i = 0; i < 6; i++) { where(b->by[i], w, 80); fprintf(g_log, "   made by %s", w); if (b->freed) { where(b->fby[i], w, 80); fprintf(g_log, "   freed by %s", w); } fprintf(g_log, "\n"); } }
    uint32_t *sp = (void *)(uintptr_t)x->Esp; fprintf(g_log, "  stack:"); int k = 0; for (int i = 0; i < 400 && k < 24; i++) { if (IsBadReadPtr(sp + i, 4)) break; HMODULE m; MEMORY_BASIC_INFORMATION mi; if (sp[i] > 0x10000 && VirtualQuery((void *)(uintptr_t)sp[i], &mi, sizeof mi) && mi.Type == MEM_IMAGE && (mi.Protect & 0xF0) && GetModuleHandleExA(6, (LPCSTR)(uintptr_t)sp[i], &m)) { where((void *)(uintptr_t)sp[i], w, 80); fprintf(g_log, " %s", w); k++; } }
    fprintf(g_log, "\n"); fflush(g_log); return EXCEPTION_CONTINUE_SEARCH;
}
typedef struct { ULONG Flags; const UNICODE_STRING *Full, *Base; PVOID DllBase; ULONG Size; } NOTE;
static VOID CALLBACK loaded(ULONG why, const NOTE *n, PVOID c) { (void)c; if (why == 1) hook(n->DllBase); }
BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID r)
{
    (void)h; (void)r; if (why != DLL_PROCESS_ATTACH) return TRUE;
    GetModuleFileNameA(NULL, g_dir, sizeof g_dir); char *s = strrchr(g_dir, '\\'); if (s) *s = 0; char lp[MAX_PATH]; snprintf(lp, sizeof lp, "%s\\guard.log", g_dir); g_log = fopen(lp, "w");
    char v[8]; if (GetEnvironmentVariableA("GUARD_ALIGN", v, 8)) g_align = atoi(v);
    InitializeCriticalSection(&g_cs); g_b = VirtualAlloc(NULL, sizeof(Blk) * MAXB, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE); g_map = VirtualAlloc(NULL, 4 << 20, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    HMODULE k = GetModuleHandleA("kernel32.dll"), c = LoadLibraryA("msvcrt.dll");
    r_HeapFree = (void *)GetProcAddress(k, "HeapFree"); r_ReAlloc = (void *)GetProcAddress(k, "HeapReAlloc"); r_Size = (void *)GetProcAddress(k, "HeapSize"); r_free = (void *)GetProcAddress(c, "free"); r_realloc = (void *)GetProcAddress(c, "realloc");
    AddVectoredExceptionHandler(1, fault);
    HMODULE m[256]; DWORD n = 0; BOOL (WINAPI *epm)(HANDLE, HMODULE *, DWORD, DWORD *) = (void *)GetProcAddress(k, "K32EnumProcessModules"); if (epm && epm(GetCurrentProcess(), m, sizeof m, &n)) for (DWORD i = 0; i < n / 4; i++) hook((BYTE *)m[i]);
    LONG (NTAPI *reg)(ULONG, void *, void *, void **) = (void *)GetProcAddress(GetModuleHandleA("ntdll.dll"), "LdrRegisterDllNotification"); void *ck; fprintf(g_log, "notification %ld\n", reg ? reg(0, loaded, NULL, &ck) : -1); fflush(g_log); return TRUE;
}
