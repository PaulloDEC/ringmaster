/* See install.h. */
#include "install.h"
#include "unpack.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BACKUP "Ringmaster backups\\Before Ringmaster"
#define TEMP   "Ringmaster temp"
#define PLEN   600

const PackFile *g_pack; int g_npack; uint32_t g_pack_build; char g_pack_version[32];
int inst_test_fail;
static char g_exe[PLEN]; static uint64_t g_base;
static const uint8_t k_zero[32];

/* ------------------------------------------------------------ small things */
static void join(char *o, const char *dir, const char *rel) { snprintf(o, PLEN, "%s\\%s", dir, rel); }
static int exists(const char *p) { DWORD a = GetFileAttributesA(p); return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY); }
static int is_dir(const char *p) { DWORD a = GetFileAttributesA(p); return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY); }
static int same(const uint8_t *a, const uint8_t *b) { return !memcmp(a, b, 32); }
/* every folder on the way to a file */
static void make_dirs(const char *file)
{
    char p[PLEN]; snprintf(p, sizeof p, "%s", file);
    for (char *c = p; *c; c++) if (*c == '\\' && c > p + 2 && c[-1] != '\\') { *c = 0; CreateDirectoryA(p, NULL); *c = '\\'; }
}
/* files copied from a disc are often read-only */
static void unlock(const char *p)
{
    DWORD a = GetFileAttributesA(p);
    if (a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_READONLY)) SetFileAttributesA(p, a & ~(DWORD)FILE_ATTRIBUTE_READONLY);
}
static int64_t file_size(const char *p)
{
    WIN32_FILE_ATTRIBUTE_DATA d;
    return GetFileAttributesExA(p, GetFileExInfoStandard, &d) ? (int64_t)d.nFileSizeHigh << 32 | d.nFileSizeLow : -1;
}
static int hash_file(const char *p, uint8_t out[32], Progress pr, const char *what)
{
    HANDLE f = CreateFileA(p, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    enum { N = 1 << 20 }; uint8_t *b = malloc(N); DWORD got; Sha256 s; int64_t all = file_size(p), at = 0; int ok = b != NULL;
    sha256_init(&s);
    while (ok) {
        if (!ReadFile(f, b, N, &got, NULL)) { ok = 0; break; }
        if (!got) break;
        sha256_add(&s, b, got); at += got;
        if (pr && all > 0) pr((int)(at * 100 / all), what);
    }
    free(b); CloseHandle(f);
    if (ok) sha256_end(&s, out);
    return ok;
}
static int write_file(const char *p, const void *d, DWORD n)
{
    make_dirs(p); unlock(p);
    HANDLE f = CreateFileA(p, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    DWORD w = 0; int ok = WriteFile(f, d, n, &w, NULL) && w == n && FlushFileBuffers(f);
    if (!CloseHandle(f)) ok = 0;
    return ok;
}
static void remove_tree(const char *dir)
{
    char q[PLEN]; WIN32_FIND_DATAA d; join(q, dir, "*");
    HANDLE h = FindFirstFileA(q, &d);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (!strcmp(d.cFileName, ".") || !strcmp(d.cFileName, "..")) continue;
            join(q, dir, d.cFileName);
            if (d.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) continue;      /* never through a link */
            if (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) remove_tree(q); else { unlock(q); DeleteFileA(q); }
        } while (FindNextFileA(h, &d));
        FindClose(h);
    }
    RemoveDirectoryA(dir);
}
/* copies a folder; newer = only over older files, keeping what is replaced in 'old'. Number of files, -1 on failure */
static int copy_tree(const char *from, const char *to, int newer, const char *old)
{
    char q[PLEN], a[PLEN], b[PLEN], o[PLEN]; WIN32_FIND_DATAA d; int n = 0; join(q, from, "*");
    HANDLE h = FindFirstFileA(q, &d);
    if (h == INVALID_HANDLE_VALUE) return 0;
    do {
        if (!strcmp(d.cFileName, ".") || !strcmp(d.cFileName, "..") || (d.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) continue;
        join(a, from, d.cFileName); join(b, to, d.cFileName); if (old) join(o, old, d.cFileName);
        if (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            int k = copy_tree(a, b, newer, old ? o : NULL);
            if (k < 0) { n = -1; break; }
            n += k; continue;
        }
        WIN32_FILE_ATTRIBUTE_DATA t;
        if (newer && GetFileAttributesExA(b, GetFileExInfoStandard, &t)) {
            if (CompareFileTime(&d.ftLastWriteTime, &t.ftLastWriteTime) <= 0) continue;
            if (old) { make_dirs(o); if (!CopyFileA(b, o, FALSE)) { n = -1; break; } }
        }
        make_dirs(b); unlock(b);
        if (!CopyFileA(a, b, FALSE)) { n = -1; break; }
        n++;
    } while (FindNextFileA(h, &d));
    FindClose(h);
    return n;
}

/* ------------------------------------------------------------ the pack */
static int read_at(const char *exe, uint64_t off, void *to, DWORD n)
{
    HANDLE f = CreateFileA(exe, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    LARGE_INTEGER p; p.QuadPart = (LONGLONG)off; DWORD got = 0;
    int ok = SetFilePointerEx(f, p, NULL, FILE_BEGIN) && ReadFile(f, to, n, &got, NULL) && got == n;
    CloseHandle(f);
    return ok;
}
int pack_open(const char *exe)
{
    struct { char mark[8]; uint64_t base; uint32_t len, build; } end;
    struct { char mark[8]; uint32_t n, build; char version[32]; } head;
    int64_t size = file_size(exe);
    g_npack = 0;
    if (size < (int64_t)sizeof end || !read_at(exe, (uint64_t)size - sizeof end, &end, sizeof end) || memcmp(end.mark, "RMPKEND1", 8)) return 0;
    if (end.base + end.len + sizeof end != (uint64_t)size || !read_at(exe, end.base, &head, sizeof head) || memcmp(head.mark, "RMPACK01", 8) ||
        head.n < 1 || head.n > 1000) return 0;
    PackFile *t = malloc(head.n * sizeof *t);
    if (!t || !read_at(exe, end.base + sizeof head, t, head.n * (DWORD)sizeof *t)) { free(t); return 0; }
    for (uint32_t i = 0; i < head.n; i++) {
        t[i].path[63] = 0;
        if (strstr(t[i].path, "..") || strchr(t[i].path, ':') || t[i].path[0] == '\\' || t[i].packed > end.len || t[i].off > end.len - t[i].packed) { free(t); return 0; }
    }
    free((void *)g_pack); g_pack = t; g_npack = (int)head.n; g_pack_build = head.build;
    memcpy(g_pack_version, head.version, 32); g_pack_version[31] = 0;
    snprintf(g_exe, sizeof g_exe, "%s", exe); g_base = end.base;
    return 1;
}
/* unpacks one file and checks it */
static int unpack_to(const PackFile *f, const char *to)
{
    uint8_t *z = malloc(f->packed + 1), *d = malloc((size_t)f->size + 1), h[32]; Sha256 s;
    int ok = z && d && read_at(g_exe, g_base + f->off, z, f->packed) && inflate_raw(z, f->packed, d, f->size);
    if (ok) { sha256_init(&s); sha256_add(&s, d, f->size); sha256_end(&s, h); ok = same(h, f->sha); }
    ok = ok && write_file(to, d, f->size) && hash_file(to, h, NULL, NULL) && same(h, f->sha);
    free(z); free(d);
    return ok;
}

/* ------------------------------------------------------------ looking */
static int ext_is(const char *p, const char *e) { size_t n = strlen(p), k = strlen(e); return n > k && !_stricmp(p + n - k, e); }
/* the files that make the version (not psycho.exe, the original launcher: fan patches change it, and Ringmaster doesn't use it) */
static int is_program(const PackFile *f)
{
    return f->kind == PK_OFFICIAL && !same(f->sha10, k_zero) && _stricmp(f->path, "psycho.exe") &&
           (ext_is(f->path, ".exe") || ext_is(f->path, ".dll") || ext_is(f->path, ".lto"));
}
static int is_media(const char *p) { return !_strnicmp(p, "music\\", 6) || !_strnicmp(p, "movies\\", 7) || !_strnicmp(p, "miles\\", 6); }
int inst_is_game(const char *dir)
{
    char p[PLEN]; int n = 0; static const char *k[] = { "CLIENT.EXE", "psycho.rez", "cshell.dll", "object.lto" };
    for (int i = 0; i < 4; i++) { join(p, dir, k[i]); n += exists(p); }
    return n >= 2;
}
static int holds(const char *p, const char *text)
{
    int64_t n = file_size(p); size_t k = strlen(text); int hit = 0;
    if (n <= 0 || n > 32 << 20) return 0;
    char *b = malloc((size_t)n);
    if (b && read_at(p, 0, b, (DWORD)n)) for (int64_t i = 0; i + (int64_t)k <= n && !hit; i++) hit = b[i] == text[0] && !memcmp(b + i, text, k);
    free(b);
    return hit;
}
static void add_step(Scan *s, const char *path, int act, const PackFile *f)
{
    if (s->nsteps >= MAX_STEPS) return;
    Step *t = &s->step[s->nsteps++]; snprintf(t->path, sizeof t->path, "%s", path); t->act = act; t->f = f;
}
static void add_line(Scan *s, const char *t) { size_t n = strlen(s->list); if (n + strlen(t) + 3 < sizeof s->list) snprintf(s->list + n, sizeof s->list - n, "%s%s", n ? "\r\n" : "", t); }

void inst_scan(const char *dir, Scan *s, Progress pr)
{
    char p[PLEN]; uint8_t h[32]; int now113 = 0, is10 = 0, prog = 0, lost = 0;
    enum { F_GONE, F_NOW, F_10, F_ALT, F_OTHER }; uint8_t *k = calloc((size_t)g_npack + 1, 1);
    memset(s, 0, sizeof *s);
    if (!k) return;
    char client[PLEN], rez[PLEN]; join(client, dir, "CLIENT.EXE"); join(rez, dir, "psycho.rez");
    if (!inst_is_game(dir)) { free(k); return; }
    if (!exists(rez)) { s->st = GS_NODATA; free(k); return; }

    for (int i = 0; i < g_npack; i++) {
        const PackFile *f = &g_pack[i]; join(p, dir, f->path);
        int big = !_stricmp(f->path, "psycho.rez");
        if (!exists(p)) k[i] = F_GONE;
        else if (f->kind == PK_BASE && is_media(f->path)) k[i] = f->size && file_size(p) != f->size ? F_OTHER : F_NOW;     /* 136 MB: by size */
        else if (!hash_file(p, h, big ? pr : NULL, "Checking the game's files...")) k[i] = F_OTHER;
        else k[i] = same(h, f->sha) ? F_NOW : same(h, f->sha10) && !same(f->sha10, k_zero) ? F_10 : same(h, f->alt) && !same(f->alt, k_zero) ? F_ALT : F_OTHER;
        if (big && k[i] != F_NOW) { s->st = GS_FOREIGN; free(k); return; }
        if (f->kind == PK_BASE && !big && k[i] != F_NOW) {
            if (is_media(f->path)) s->missing_media++;
            else if (k[i] == F_GONE) { lost++; add_line(s, f->path); }
        }
        if (is_program(f)) {
            prog++; now113 += k[i] == F_NOW || k[i] == F_ALT; is10 += k[i] == F_10;
            if (k[i] == F_OTHER) s->unknown++;
        }
    }
    if (lost) { s->st = GS_BROKEN; free(k); return; }
    s->st = now113 == prog ? GS_113 : is10 == prog ? GS_10 : GS_MIXED;
    if (s->st == GS_MIXED) for (int i = 0; i < g_npack; i++) if (is_program(&g_pack[i]) && k[i] == F_OTHER) add_line(s, g_pack[i].path);
    join(p, dir, "d3d.ren"); s->had_rm = holds(p, "Ringmaster renderer");

    for (int i = 0; i < g_npack; i++) {
        const PackFile *f = &g_pack[i];
        if (f->kind == PK_BASE || k[i] == F_NOW) continue;
        if (f->kind == PK_INI && k[i] != F_GONE) continue;
        /* a crosshair that this very build put there and the player threw out stays out */
        if (f->kind == PK_INI && !_strnicmp(f->path, "interface\\crosshairs\\", 21) && inst_done_build(dir) == (int)g_pack_build) continue;
        /* on a 1.13 game, changed texts, settings and the original launcher are the player's own doing */
        if (f->kind == PK_OFFICIAL && s->st == GS_113 && k[i] == F_OTHER && !is_program(f) && !ext_is(f->path, ".rez")) continue;
        add_step(s, f->path, k[i] == F_GONE ? DO_ADD : DO_REPLACE, f);
    }
    free(k);
    /* fan patches that load themselves into the game and change it (dxwrapper, DDrawCompat, PsychoFixer...) */
    static const char *hook[] = { "ddraw.dll", "d3dimm.dll", "d3dim700.dll", "d3d8.dll", "d3d9.dll", "dsound.dll", "winmm.dll", "version.dll", "dxwrapper.dll", "dxwrapper.ini" };
    for (unsigned i = 0; i < sizeof hook / sizeof *hook; i++) { join(p, dir, hook[i]); if (exists(p)) add_step(s, hook[i], DO_MOVE, NULL); }
    WIN32_FIND_DATAA d; join(p, dir, "*.asi"); HANDLE fh = FindFirstFileA(p, &d);
    if (fh != INVALID_HANDLE_VALUE) { do if (ext_is(d.cFileName, ".asi")) add_step(s, d.cFileName, DO_MOVE, NULL); while (FindNextFileA(fh, &d)); FindClose(fh); }
    /* this program itself */
    uint8_t me[32]; join(p, dir, "Ringmaster.exe");
    if (_stricmp(p, g_exe) && hash_file(g_exe, me, NULL, NULL) && !(hash_file(p, h, NULL, NULL) && same(h, me))) add_step(s, "Ringmaster.exe", exists(p) ? DO_REPLACE : DO_ADD, NULL);
    if (s->st == GS_113 && !s->nsteps) s->st = GS_READY;
}

int inst_find(char *dir, int len)
{
    static const char *sub[] = { "Psycho", "Psycho Circus", "KISS Psycho Circus", "KISS Psycho Circus The Nightmare Child", "Third Law Interactive\\Psycho Circus",
                                 "Gathering of Developers\\Psycho Circus", "Gathering of Developers\\KISS Psycho Circus", "Games\\Psycho Circus", "Games\\KISS Psycho Circus" };
    HKEY k; char v[PLEN]; DWORD n = sizeof v - 1, type = 0;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\Third Law Interactive\\Psycho Circus Launcher\\1.0", 0, KEY_READ, &k) == ERROR_SUCCESS) {
        LONG r = RegQueryValueExA(k, "InstallPath", NULL, &type, (BYTE *)v, &n); RegCloseKey(k);
        if (r == ERROR_SUCCESS && type == REG_SZ) {
            v[n < sizeof v ? n : sizeof v - 1] = 0; n = (DWORD)strlen(v); while (n > 3 && (v[n - 1] == '\\' || v[n - 1] == '/')) v[--n] = 0;
            if (n && inst_is_game(v)) { snprintf(dir, len, "%s", v); return 1; }
        }
    }
    char root[3][PLEN] = { "C:", "", "" };
    GetEnvironmentVariableA("ProgramFiles(x86)", root[1], PLEN); GetEnvironmentVariableA("ProgramFiles", root[2], PLEN);
    for (int r = 0; r < 3; r++) for (unsigned i = 0; root[r][0] && i < sizeof sub / sizeof *sub; i++) {
        join(v, root[r], sub[i]); if (inst_is_game(v)) { snprintf(dir, len, "%s", v); return 1; }
    }
    return 0;
}
int inst_writable(const char *dir)
{
    char p[PLEN]; join(p, dir, "ringmaster_write_test.tmp");
    HANDLE f = CreateFileA(p, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_FLAG_DELETE_ON_CLOSE, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    CloseHandle(f);
    return 1;
}

/* ------------------------------------------------------------ the undo list: BACKUP\undo.txt
 *   R path     the file as it was is in the backup folder
 *   A path     wasn't there before
 *   M path     moved into the backup folder
 * The first entry for a file stays for good, so updating Ringmaster later never loses the original. */
typedef struct { char how; char path[MAX_PATH]; } Undo;
static Undo *g_undo; static int g_nundo;
static void undo_load(const char *dir)
{
    char p[PLEN], l[PLEN]; free(g_undo); g_undo = NULL; g_nundo = 0;
    join(p, dir, BACKUP "\\undo.txt");
    FILE *f = fopen(p, "r");
    if (!f) return;
    while (fgets(l, sizeof l, f)) {
        l[strcspn(l, "\r\n")] = 0;
        if (!strchr("RAM", l[0]) || l[1] != ' ' || !l[2] || strstr(l, "..") || strchr(l + 2, ':') || l[2] == '\\') continue;
        Undo *t = realloc(g_undo, sizeof *t * (size_t)(g_nundo + 1)); if (!t) break;
        g_undo = t; t += g_nundo++; t->how = l[0]; snprintf(t->path, sizeof t->path, "%s", l + 2);
    }
    fclose(f);
}
static Undo *undo_get(const char *path) { for (int i = 0; i < g_nundo; i++) if (!_stricmp(g_undo[i].path, path)) return &g_undo[i]; return NULL; }
static int undo_add(char how, const char *path)
{
    Undo *t = realloc(g_undo, sizeof *t * (size_t)(g_nundo + 1)); if (!t) return 0;
    g_undo = t; t += g_nundo++; t->how = how; snprintf(t->path, sizeof t->path, "%s", path);
    return 1;
}
static int undo_save(const char *dir)
{
    size_t cap = 200 + (size_t)g_nundo * (MAX_PATH + 4), n; char *b = malloc(cap), p[PLEN];
    if (!b) return 0;
    n = (size_t)snprintf(b, cap, "Ringmaster: what to put back when it is removed. Please leave this file here.\r\n");
    for (int i = 0; i < g_nundo; i++) n += (size_t)snprintf(b + n, cap - n, "%c %s\r\n", g_undo[i].how, g_undo[i].path);
    join(p, dir, BACKUP "\\undo.new");
    int ok = write_file(p, b, (DWORD)n);
    char q[PLEN]; join(q, dir, BACKUP "\\undo.txt");
    ok = ok && MoveFileExA(p, q, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    free(b);
    return ok;
}
int inst_can_undo(const char *dir) { undo_load(dir); return g_nundo > 0; }

/* ------------------------------------------------------------ doing it */
static int in_use(const char *p)
{
    HANDLE f = CreateFileA(p, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (f != INVALID_HANDLE_VALUE) { CloseHandle(f); return 0; }
    return GetLastError() == ERROR_SHARING_VIOLATION;
}
int inst_apply(const char *dir, const Scan *s, Progress pr, char *err, int errlen)
{
    char p[PLEN], q[PLEN], t[PLEN], bk[PLEN], tmp[PLEN]; int n = s->nsteps, i, done = 0; uint8_t a[32], b[32];
    join(tmp, dir, TEMP); join(bk, dir, BACKUP);
    ULARGE_INTEGER room; uint64_t need = 20u << 20;
    for (i = 0; i < n; i++) { if (s->step[i].f) need += s->step[i].f->size; join(p, dir, s->step[i].path); if (exists(p)) need += (uint64_t)file_size(p); }
    if (GetDiskFreeSpaceExA(dir, &room, NULL, NULL) && room.QuadPart < need) {
        snprintf(err, errlen, "There isn't enough free space on the disk: about %u MB are needed. Nothing was changed.", (unsigned)(need >> 20)); return 0; }

    /* 1: nothing may be in use; read-only marks (files from a disc) off */
    for (i = 0; i < n; i++) {
        join(p, dir, s->step[i].path);
        if (!exists(p)) continue;
        unlock(p);
        if (in_use(p)) { snprintf(err, errlen, "%s is in use. Please close the game (and any other Ringmaster window) and try again. Nothing was changed.", s->step[i].path); return 0; }
    }
    /* 2: every new file, unpacked and checked, beside the game's */
    if (is_dir(tmp)) remove_tree(tmp);
    for (i = 0; i < n; i++) {
        const Step *k = &s->step[i];
        if (k->act == DO_MOVE) continue;
        snprintf(t, sizeof t, "%s\\new\\%s", tmp, k->path);
        if (pr) pr(5 + 45 * i / n, "Unpacking the new files...");
        make_dirs(t);
        if (k->f ? !unpack_to(k->f, t) : !CopyFileA(g_exe, t, FALSE)) {
            snprintf(err, errlen, "Couldn't unpack %s. The download may be damaged, or an antivirus program stepped in. Nothing was changed.", k->path); remove_tree(tmp); return 0; }
    }
    /* 3: the originals, copied and checked; then the undo list, before the first change */
    undo_load(dir);
    if (!g_nundo) {          /* the first time: settings, profiles and saved games too */
        snprintf(q, sizeof q, "%s\\Settings and saves", bk);
        join(p, dir, "autoexec.cfg"); join(t, q, "autoexec.cfg"); int ok = 1;
        if (exists(p)) { make_dirs(t); ok = CopyFileA(p, t, FALSE); }
        static const char *f[] = { "profiles", "save" };
        for (i = 0; i < 2 && ok; i++) { join(p, dir, f[i]); join(t, q, f[i]); ok = copy_tree(p, t, 0, NULL) >= 0; }
        if (!ok) { snprintf(err, errlen, "Couldn't back up your settings and saved games. Nothing was changed."); remove_tree(tmp); return 0; }
    }
    for (i = 0; i < n; i++) {
        const Step *k = &s->step[i]; join(p, dir, k->path); join(q, bk, k->path);
        if (pr) pr(50 + 25 * i / n, "Backing up the original files...");
        if (undo_get(k->path)) continue;
        if (exists(p)) {
            make_dirs(q); unlock(q);
            if (!CopyFileA(p, q, FALSE) || !hash_file(p, a, NULL, NULL) || !hash_file(q, b, NULL, NULL) || !same(a, b)) {
                snprintf(err, errlen, "Couldn't back up %s. Nothing was changed.", k->path); remove_tree(tmp); return 0; }
        }
        undo_add(k->act == DO_MOVE ? 'M' : exists(p) ? 'R' : 'A', k->path);
    }
    if (!undo_save(dir)) { snprintf(err, errlen, "Couldn't write the undo list. Nothing was changed."); remove_tree(tmp); return 0; }

    /* 4: the change itself: each old file aside, its new one in place. On any failure all of it goes back */
    for (i = 0; i < n; i++) {
        const Step *k = &s->step[i]; join(p, dir, k->path);
        if (pr) pr(75 + 22 * i / n, "Updating the game...");
        snprintf(q, sizeof q, "%s\\old\\%s", tmp, k->path); make_dirs(q);
        int had = exists(p);
        if (inst_test_fail && i + 1 == inst_test_fail) { SetLastError(ERROR_ACCESS_DENIED); break; }
        if (had && !MoveFileExA(p, q, MOVEFILE_WRITE_THROUGH)) break;
        done = i + 1;
        if (k->act == DO_MOVE) continue;
        snprintf(t, sizeof t, "%s\\new\\%s", tmp, k->path); make_dirs(p);
        if (!MoveFileExA(t, p, MOVEFILE_WRITE_THROUGH)) break;
    }
    if (i < n) {
        DWORD e = GetLastError(); int back = 1;
        for (int j = done - 1; j >= 0; j--) {
            join(p, dir, s->step[j].path); snprintf(q, sizeof q, "%s\\old\\%s", tmp, s->step[j].path);
            if (s->step[j].act != DO_MOVE && exists(p)) DeleteFileA(p);
            if (exists(q) && !MoveFileExA(q, p, MOVEFILE_REPLACE_EXISTING)) back = 0;
        }
        if (back) { remove_tree(tmp); snprintf(err, errlen, "Couldn't replace %s (Windows error %lu). Everything was put back as it was.", s->step[i].path, e); }
        else snprintf(err, errlen, "Couldn't replace %s (Windows error %lu), and not every file could be put back. The originals are in \"" BACKUP "\". Please close other programs and run the update again.", s->step[i].path, e);
        return 0;
    }
    if (pr) pr(98, "Finishing...");
    remove_tree(tmp);
    return 1;
}

int inst_undo(const char *dir, char *err, int errlen)
{
    char p[PLEN], q[PLEN], bk[PLEN]; int left = 0; join(bk, dir, BACKUP);
    undo_load(dir);
    if (!g_nundo) { snprintf(err, errlen, "There is no backup from before Ringmaster here."); return 0; }
    /* everything needed is there and nothing is in use, before touching anything */
    for (int i = 0; i < g_nundo; i++) {
        join(p, dir, g_undo[i].path); join(q, bk, g_undo[i].path);
        if (g_undo[i].how != 'A' && !exists(q)) { snprintf(err, errlen, "The backup of %s is missing, so nothing was changed.", g_undo[i].path); return 0; }
        if (_stricmp(p, g_exe) && exists(p)) { unlock(p); if (in_use(p)) { snprintf(err, errlen, "%s is in use. Please close the game and try again. Nothing was changed.", g_undo[i].path); return 0; } }
    }
    for (int i = 0; i < g_nundo; i++) {
        join(p, dir, g_undo[i].path); join(q, bk, g_undo[i].path);
        if (!_stricmp(g_undo[i].path, "Ringmaster.exe")) continue;        /* it is running; the player deletes it */
        if (g_undo[i].how == 'A') { if (exists(p) && !DeleteFileA(p)) left++; }
        else { unlock(q); if (!CopyFileA(q, p, FALSE)) left++; }
    }
    if (left) { snprintf(err, errlen, "%d file(s) couldn't be put back. The backup is still in \"" BACKUP "\"; please try again.", left); return 0; }
    static const char *own[] = { "ringmaster_ren.ini", "dinput_proxy.ini", "ringmaster.ini", "ringmaster_ren.log", "dinput_proxy.log" };
    for (int i = 0; i < 5; i++) { join(p, dir, own[i]); DeleteFileA(p); }
    join(p, bk, "Settings and saves\\autoexec.cfg"); join(q, dir, "autoexec.cfg");
    char now[PLEN]; join(now, bk, "Settings and saves\\autoexec.cfg with Ringmaster"); make_dirs(now);     /* kept, in case */
    unlock(q); MoveFileExA(q, now, MOVEFILE_REPLACE_EXISTING);
    if (exists(p)) CopyFileA(p, q, FALSE);                                /* none there: the game had never run */
    SYSTEMTIME st; GetLocalTime(&st);                                    /* kept under another name: it also holds the old saved games */
    snprintf(q, sizeof q, "%s\\Ringmaster backups\\Undone %04d-%02d-%02d %02d%02d%02d", dir, st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    if (!MoveFileA(bk, q)) { join(p, bk, "undo.txt"); DeleteFileA(p); }
    g_nundo = 0;
    return 1;
}

int inst_done_build(const char *dir) { char p[PLEN]; join(p, dir, "ringmaster.ini"); return (int)GetPrivateProfileIntA("Setup", "Build", 0, p); }
void inst_set_done(const char *dir)
{
    char p[PLEN], v[16]; join(p, dir, "ringmaster.ini"); snprintf(v, sizeof v, "%u", (unsigned)g_pack_build);
    WritePrivateProfileStringA("Setup", "Build", v, p);
}

/* For a game under Program Files, Windows quietly kept what old programs wrote in the user's VirtualStore folder, and
 * goes on showing the game those copies even when the real folder can be written. Newer ones are brought over. */
int inst_virtualstore(const char *dir, char *err, int errlen)
{
    char v[PLEN], o[PLEN], old[PLEN], base[PLEN] = "";
    if (!GetEnvironmentVariableA("LOCALAPPDATA", base, sizeof base) || !dir[0] || dir[1] != ':' || dir[2] != '\\') return 0;
    snprintf(v, sizeof v, "%s\\VirtualStore%s", base, dir + 2);
    if (!is_dir(v)) return 0;
    snprintf(old, sizeof old, "%s\\Ringmaster backups\\Before VirtualStore", dir);
    static const char *own[] = { "profiles", "save" };                   /* only what is the player's: never program files */
    int n = 0; char a[PLEN], b[PLEN], c[PLEN]; WIN32_FILE_ATTRIBUTE_DATA x, y;
    for (int i = 0; i < 2 && n >= 0; i++) { join(a, v, own[i]); join(b, dir, own[i]); join(c, old, own[i]); int k = copy_tree(a, b, 1, c); n = k < 0 ? -1 : n + k; }
    join(a, v, "autoexec.cfg"); join(b, dir, "autoexec.cfg"); join(c, old, "autoexec.cfg");
    if (n >= 0 && GetFileAttributesExA(a, GetFileExInfoStandard, &x) &&
        (!GetFileAttributesExA(b, GetFileExInfoStandard, &y) || CompareFileTime(&x.ftLastWriteTime, &y.ftLastWriteTime) > 0)) {
        if (exists(b)) { make_dirs(c); CopyFileA(b, c, FALSE); unlock(b); }
        n = CopyFileA(a, b, FALSE) ? n + 1 : -1;
    }
    if (n < 0) { snprintf(err, errlen, "Couldn't bring over the settings and saved games Windows kept in %s.", v); return -1; }
    snprintf(o, sizeof o, "%s (moved by Ringmaster)", v);
    if (!MoveFileA(v, o)) { snprintf(err, errlen, "Couldn't rename %s; the game may keep using the files in it.", v); return -1; }
    return n;
}
