/* The installer's window: what was found, one button to bring it up to date, progress. The work is in install.c,
 * on a thread of its own. When Windows doesn't let the player write in the game's folder (Program Files), a second,
 * elevated copy of this program does it (-apply), reporting through a small file; this window stays the player's own,
 * so the game is never started as administrator. */
#include "setup.h"
#include "install.h"
#include "settings.h"
#include "bindings.h"
#include <commctrl.h>
#include <shellapi.h>
#include <shlobj.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { ID_GO = 100, ID_SKIP, ID_QUIT, ID_BROWSE, ID_LINK };
enum { WM_STEP = WM_APP + 1, WM_DONE };
enum { J_SCAN, J_APPLY };
#define SHORTCUT "KISS Psycho Circus (Ringmaster).lnk"

/* tests build with this to take the administrator route everywhere */
#ifdef RM_TEST_ELEVATE
#define CAN_WRITE(d) 0
#else
#define CAN_WRITE(d) inst_writable(d)
#endif

static HINSTANCE s_inst; static HWND s_win, s_head, s_text, s_list, s_dir, s_browse, s_bar, s_note, s_link, s_go, s_skip, s_quit;
static HFONT s_font, s_big; static HBITMAP s_banner; static UINT s_dpi = 96;
static char s_exe[MAX_PATH], s_game[MAX_PATH], s_err[700]; static Scan s_scan;
static int s_busy, s_job, s_ok, s_result = -1, s_playable; static volatile LONG s_pct; static const char *volatile s_what = "";

static int S(int v) { return MulDiv(v, (int)s_dpi, 96); }
static void place(void);
static void report(int pct, const char *what) { InterlockedExchange(&s_pct, pct); s_what = what; PostMessageA(s_win, WM_STEP, 0, 0); }
static int file_id(const char *p, BY_HANDLE_FILE_INFORMATION *b)
{
    HANDLE h = CreateFileA(p, 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    int ok = GetFileInformationByHandle(h, b) != 0; CloseHandle(h); return ok;
}
/* The same file on disk, however its path is written (short names, linked folders). */
static int same_file(const char *a, const char *b)
{
    BY_HANDLE_FILE_INFORMATION x, y;
    return file_id(a, &x) && file_id(b, &y) && x.dwVolumeSerialNumber == y.dwVolumeSerialNumber && x.nFileIndexHigh == y.nFileIndexHigh && x.nFileIndexLow == y.nFileIndexLow;
}

/* ------------------------------------------------------------ with administrator rights */
/* the elevated copy: -apply|-undo "<game>" "<report file>" */
static char s_report[MAX_PATH];
static void write_report(char k, int pct, const char *t)
{
    char b[900]; int n = snprintf(b, sizeof b, "%c%3d %s\n", k, pct, t); DWORD w;
    HANDLE f = CreateFileA(s_report, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return;
    WriteFile(f, b, (DWORD)n, &w, NULL); SetEndOfFile(f); CloseHandle(f);
}
static void report_out(int pct, const char *what) { static int last = -1; if (pct != last) { last = pct; write_report('P', pct, what); } }
/* let the players of this PC change the game's folder: the game itself writes its settings and saves there */
static void open_folder_rights(const char *dir)
{
    char sys[MAX_PATH], cmd[900]; GetSystemDirectoryA(sys, sizeof sys);
    snprintf(cmd, sizeof cmd, "\"%s\\icacls.exe\" \"%s\" /grant *S-1-5-32-545:(OI)(CI)M /C /Q", sys, dir);
    STARTUPINFOA si; PROCESS_INFORMATION pi; memset(&si, 0, sizeof si); si.cb = sizeof si;
    if (CreateProcessA(NULL, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) { WaitForSingleObject(pi.hProcess, 60000); CloseHandle(pi.hThread); CloseHandle(pi.hProcess); }
}
static int quoted(const char **p, char *out, int len)
{
    const char *a = strchr(*p, '"'), *b = a ? strchr(a + 1, '"') : NULL;
    if (!b || b - a - 1 >= len) return 0;
    snprintf(out, len, "%.*s", (int)(b - a - 1), a + 1); *p = b + 1;
    return 1;
}
static int elevated(const char *cmd)
{
    char dir[MAX_PATH], err[600] = ""; const char *p = cmd; int undo = !strncmp(cmd, "-undo ", 6), ok;
    if (!quoted(&p, dir, sizeof dir) || !quoted(&p, s_report, sizeof s_report) || !inst_is_game(dir)) return 2;
    if (undo) ok = inst_undo(dir, err, sizeof err);
    else {
        inst_scan(dir, &s_scan, NULL);
        ok = s_scan.st == GS_10 || s_scan.st == GS_MIXED || s_scan.st == GS_113 || s_scan.st == GS_READY;
        ok = ok && inst_apply(dir, &s_scan, report_out, err, sizeof err);
        if (ok) { inst_set_done(dir); open_folder_rights(dir); }
    }
    write_report(ok ? 'D' : 'E', 100, err);
    return !ok;
}
static int run_elevated(const char *what, const char *dir, Progress pr, char *err, int errlen)
{
    char tmp[MAX_PATH], par[900], b[900]; GetTempPathA(sizeof tmp, tmp); GetTempFileNameA(tmp, "rmr", 0, s_report);
    snprintf(par, sizeof par, "%s \"%s\" \"%s\"", what, dir, s_report);
    SHELLEXECUTEINFOA x; memset(&x, 0, sizeof x); x.cbSize = sizeof x; x.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC;
    x.hwnd = s_win; x.lpVerb = "runas"; x.lpFile = s_exe; x.lpParameters = par; x.nShow = SW_HIDE;
    if (!ShellExecuteExA(&x) || !x.hProcess) {
        snprintf(err, errlen, GetLastError() == ERROR_CANCELLED ? "Windows needs your permission to change this folder, and it wasn't given. Nothing was changed."
                                                                 : "Couldn't start with administrator rights (error %lu). Nothing was changed.", GetLastError());
        DeleteFileA(s_report); return 0;
    }
    char last = 0; static char say[300];
    for (;;) {
        int over = WaitForSingleObject(x.hProcess, 150) == WAIT_OBJECT_0; DWORD n = 0;
        HANDLE f = CreateFileA(s_report, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
        if (f != INVALID_HANDLE_VALUE) { ReadFile(f, b, sizeof b - 1, &n, NULL); CloseHandle(f); }
        b[n] = 0; b[strcspn(b, "\n")] = 0;
        if (n > 5) { last = b[0]; if (last == 'P' && pr) { snprintf(say, sizeof say, "%s", b + 5); pr(atoi(b + 1), say); } }
        if (over) break;
    }
    CloseHandle(x.hProcess); DeleteFileA(s_report);
    if (last == 'D') return 1;
    snprintf(err, errlen, "%s", last == 'E' && b[5] ? b + 5 : "The update stopped before it was finished. Please run Ringmaster again: it carries on from there.");
    return 0;
}

/* ------------------------------------------------------------ after the files */
/* a fresh start: the settings Ringmaster needs, and the first controller layout. Not worth stopping for */
static void first_settings(const char *dir)
{
    char err[256], keep[260]; static CheckRow rows[256];
    snprintf(keep, sizeof keep, "%s", g_game); snprintf(g_game, sizeof g_game, "%s", dir);
    settings_set_monitor_default(GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
    int first = settings_new_autoexec(); settings_load();
    if (first) bindings_reset_keys(0);                 /* never played: Ringmaster's keys. A player's own are left alone */
    int n = checks_run(rows, 256);
    for (int i = 0; i < n; i++) if (rows[i].kind == 1) checks_fix(&rows[i]);
    settings_save(err, sizeof err);
    snprintf(g_game, sizeof g_game, "%s", keep);
}
static int link_path(char *p) { char d[MAX_PATH]; if (SHGetFolderPathA(NULL, CSIDL_DESKTOPDIRECTORY, NULL, 0, d) != S_OK) return 0; return snprintf(p, MAX_PATH, "%s\\" SHORTCUT, d) < MAX_PATH; }
static void make_shortcut(const char *dir)
{
    char p[MAX_PATH], t[MAX_PATH]; WCHAR w[MAX_PATH]; IShellLinkA *l = NULL; IPersistFile *f = NULL;
    if (!link_path(p)) return;
    CoInitialize(NULL);
    if (CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, &IID_IShellLinkA, (void **)&l) == S_OK) {
        snprintf(t, sizeof t, "%s\\Ringmaster.exe", dir);
        l->lpVtbl->SetPath(l, t); l->lpVtbl->SetWorkingDirectory(l, dir); l->lpVtbl->SetDescription(l, "KISS Psycho Circus: The Nightmare Child, with Ringmaster");
        if (l->lpVtbl->QueryInterface(l, &IID_IPersistFile, (void **)&f) == S_OK) { MultiByteToWideChar(CP_ACP, 0, p, -1, w, MAX_PATH); f->lpVtbl->Save(f, w, TRUE); f->lpVtbl->Release(f); }
        l->lpVtbl->Release(l);
    }
    CoUninitialize();
}

static DWORD WINAPI worker(LPVOID arg)
{
    (void)arg; s_err[0] = 0;
    if (s_job == J_SCAN) { inst_scan(s_game, &s_scan, report); s_ok = 1; }
    else {
        int fresh = !s_scan.had_rm && !inst_done_build(s_game), dead = 0;
        if (CAN_WRITE(s_game)) { s_ok = inst_apply(s_game, &s_scan, report, s_err, sizeof s_err); if (s_ok) inst_set_done(s_game); }
        else { report(2, "Waiting for Windows' permission..."); s_ok = run_elevated("-apply", s_game, report, s_err, sizeof s_err); }
        if (s_ok) {
            dead = inst_virtualstore(s_game, s_err, sizeof s_err) < 0;            /* the player's own, so not in the elevated copy */
            if (fresh) first_settings(s_game);
        }
        if (!dead && s_ok) s_err[0] = 0;
    }
    PostMessageA(s_win, WM_DONE, 0, 0);
    return 0;
}
static void start(int job)
{
    s_job = job; s_busy = 1; s_pct = 0; s_what = job == J_SCAN ? "Checking the game's files..." : "Preparing...";
    EnableWindow(s_go, FALSE); EnableWindow(s_browse, FALSE); EnableWindow(s_skip, FALSE); EnableWindow(s_link, FALSE); EnableWindow(s_quit, job == J_SCAN);
    ShowWindow(s_bar, SW_SHOW); ShowWindow(s_note, SW_SHOW); SendMessageA(s_bar, PBM_SETPOS, 0, 0); SetWindowTextA(s_note, s_what);
    if (job == J_SCAN) { SetWindowTextA(s_head, "Looking at your game..."); SetWindowTextA(s_text, ""); SetWindowTextA(s_list, ""); ShowWindow(s_list, SW_HIDE); }
    place();
    HANDLE t = CreateThread(NULL, 0, worker, NULL, 0, NULL);
    if (t) CloseHandle(t); else { s_busy = 0; s_ok = 0; snprintf(s_err, sizeof s_err, "Couldn't start (error %lu).", GetLastError()); }
}

/* what was found, in words */
static void show_found(void)
{
    static char t[4000], l[6000]; const char *head = "", *go = NULL; char add[2600] = ""; t[0] = l[0] = 0; s_playable = 0;
    int moved = 0; for (int i = 0; i < s_scan.nsteps; i++) moved += s_scan.step[i].act == DO_MOVE;
    switch (s_scan.st) {
    case GS_NONE: head = "Where is the game?";
        snprintf(t, sizeof t, "%s\r\n\r\nPress Browse and choose the folder with CLIENT.EXE in it. The game can come from the disc or from a zip; it only needs to be the US version.",
                 s_game[0] ? "KISS Psycho Circus isn't in this folder." : "Ringmaster couldn't find KISS Psycho Circus on this PC."); break;
    case GS_NODATA: head = "The game isn't completely installed";
        snprintf(t, sizeof t, "Its main data file, psycho.rez, isn't in this folder. The original installer can leave it on the disc. Please install the game again with "
                 "everything included, then run Ringmaster again.\r\n\r\nNothing has been changed."); break;
    case GS_FOREIGN: head = "This version isn't supported";
        snprintf(t, sizeof t, "Ringmaster works with the US version of the game. The main data file here, psycho.rez, is from another version, or was changed or damaged.\r\n\r\n"
                 "Nothing has been changed."); break;
    case GS_BROKEN: head = "Some game files are missing";
        snprintf(t, sizeof t, "The files below belong to the original game, and the update doesn't contain them. Please install the game again, then run Ringmaster again.\r\n\r\nNothing has been changed.");
        snprintf(l, sizeof l, "%s", s_scan.list); break;
    case GS_10: head = "Ready to update your game"; go = "Update the game";
        snprintf(t, sizeof t, "This is the original US version 1.0. Ringmaster will bring it up to the official version 1.13 and add its own files."); break;
    case GS_MIXED: head = "Ready to update your game"; go = "Update the game";
        if (s_scan.unknown) {
            snprintf(t, sizeof t, "This is the US version, but some of its program files are neither 1.0 nor 1.13. That is normal after the 1.1 update or a fan patch. "
                 "Ringmaster will replace them with the official 1.13 files and add its own.");
            snprintf(add, sizeof add, "Not from 1.0 or 1.13:\r\n%s\r\n\r\n", s_scan.list);
        } else snprintf(t, sizeof t, "This is the US version, with some files from 1.0 and some from 1.13, as an update that was stopped halfway leaves it. Ringmaster will finish the job."); break;
    case GS_113: s_playable = s_scan.had_rm;
        if (s_scan.had_rm) { head = "Ready to update Ringmaster"; go = "Update Ringmaster"; snprintf(t, sizeof t, "Ringmaster is installed here, with files from a different version to this one (%s). Your settings stay as they are.", g_pack_version); }
        else { head = "Ready to add Ringmaster"; go = "Install Ringmaster"; snprintf(t, sizeof t, "Your game is already at version 1.13. Ringmaster will add its own files."); }
        break;
    case GS_READY: head = "Everything is up to date"; go = "Continue"; snprintf(t, sizeof t, "The game is at version 1.13 with this version of Ringmaster."); break;
    }
    size_t n = strlen(t);
    if (go && s_scan.nsteps) {
        n += (size_t)snprintf(t + n, sizeof t - n, "\r\n\r\nThe original files, your settings and your saved games are backed up first, and you can undo it all later from the Check tab.");
        if (moved) n += (size_t)snprintf(t + n, sizeof t - n, "\r\n\r\nOther fan patches were found. They would interfere, so they are moved into the backup.");
        if (s_scan.missing_media) n += (size_t)snprintf(t + n, sizeof t - n, "\r\n\r\nNote: %d music or movie files are missing or different, so some may not play.", s_scan.missing_media);
        if (!CAN_WRITE(s_game)) snprintf(t + n, sizeof t - n, "\r\n\r\nWindows will ask for permission, because this folder is protected. Ringmaster then lets this PC's users change it, as the game needs to.");
        size_t k = (size_t)snprintf(l, sizeof l, "%s", add); static const char *title[] = { "New files:", "Replaced, after a backup:", "Moved to the backup:" };
        for (int a = 0; a < 3; a++) for (int i = 0, first = 1; i < s_scan.nsteps; i++) if (s_scan.step[i].act == a && k < sizeof l - 400) {
            if (first) k += (size_t)snprintf(l + k, sizeof l - k, "%s%s", k && !(k > 3 && l[k - 3] == '\n') ? "\r\n\r\n" : "", title[a]);
            first = 0;
            k += (size_t)snprintf(l + k, sizeof l - k, "\r\n  %s", s_scan.step[i].path);
        }
    }
    SetWindowTextA(s_head, head); SetWindowTextA(s_text, t); SetWindowTextA(s_list, l); SetWindowTextA(s_go, go ? go : "Update the game");
    EnableWindow(s_go, go != NULL); EnableWindow(s_skip, s_playable); ShowWindow(s_skip, s_playable ? SW_SHOW : SW_HIDE);
    ShowWindow(s_link, go ? SW_SHOW : SW_HIDE); EnableWindow(s_link, TRUE); ShowWindow(s_list, l[0] ? SW_SHOW : SW_HIDE);
    ShowWindow(s_bar, SW_HIDE); ShowWindow(s_note, SW_HIDE); place(); InvalidateRect(s_win, NULL, TRUE);
    SetFocus(go ? s_go : s_browse); SendMessageA(s_win, DM_SETDEFID, go ? ID_GO : ID_BROWSE, 0);
}

static void set_dir(const char *d)
{
    snprintf(s_game, sizeof s_game, "%s", d); size_t n = strlen(s_game); while (n > 3 && s_game[n - 1] == '\\') s_game[--n] = 0;
    SetWindowTextA(s_dir, s_game[0] ? s_game : "(no folder chosen)");
    if (s_game[0]) start(J_SCAN); else { memset(&s_scan, 0, sizeof s_scan); EnableWindow(s_browse, TRUE); EnableWindow(s_quit, TRUE); show_found(); }
}
static int CALLBACK browse_cb(HWND h, UINT m, LPARAM l, LPARAM d) { (void)l; if (m == BFFM_INITIALIZED && *(const char *)d) SendMessageA(h, BFFM_SETSELECTIONA, TRUE, d); return 0; }
static void browse(void)
{
    char p[MAX_PATH], q[MAX_PATH + 16]; BROWSEINFOA b; memset(&b, 0, sizeof b);
    b.hwndOwner = s_win; b.lpszTitle = "Choose the folder KISS Psycho Circus is in (the one with CLIENT.EXE)."; b.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE; b.lpfn = browse_cb; b.lParam = (LPARAM)s_game;
    LPITEMIDLIST id = SHBrowseForFolderA(&b);
    if (!id) return;
    int ok = SHGetPathFromIDListA(id, p); CoTaskMemFree(id);
    if (!ok) return;
    if (strlen(p) > 200) { MessageBoxA(s_win, "That folder's name is too long for the game. Please move the game somewhere shorter, such as C:\\Games\\Psycho.", "Ringmaster", MB_ICONWARNING); return; }
    /* one folder too high, as zips often unpack */
    if (!inst_is_game(p)) {
        WIN32_FIND_DATAA d; snprintf(q, sizeof q, "%s\\*", p); HANDLE h = FindFirstFileA(q, &d); int hits = 0; char one[MAX_PATH] = "";
        if (h != INVALID_HANDLE_VALUE) {
            do if ((d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && d.cFileName[0] != '.' && strlen(p) + strlen(d.cFileName) < 200) {
                char c[MAX_PATH * 2]; snprintf(c, sizeof c, "%s\\%s", p, d.cFileName); if (inst_is_game(c)) { hits++; snprintf(one, sizeof one, "%s", c); }
            } while (FindNextFileA(h, &d));
            FindClose(h);
        }
        if (hits == 1) snprintf(p, sizeof p, "%s", one);
    }
    set_dir(p);
}

/* ------------------------------------------------------------ the window */
static void place(void)
{
    RECT r; GetClientRect(s_win, &r); int m = S(14), w = r.right - 2 * m, y = S(10) + S(100) * (r.right - 2 * S(10)) / S(665) + S(14), bh = S(28);
    MoveWindow(s_head, m, y, w, S(26), TRUE); y += S(32);
    MoveWindow(s_dir, m, y + S(5), w - S(110), S(18), TRUE); MoveWindow(s_browse, r.right - m - S(100), y, S(100), bh, TRUE); y += S(38);
    char t[4000]; GetWindowTextA(s_text, t, sizeof t); RECT tr = { 0, 0, w, 0 }; HDC dc = GetDC(s_win); HGDIOBJ of = SelectObject(dc, s_font);
    DrawTextA(dc, t, -1, &tr, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX | DT_EDITCONTROL); SelectObject(dc, of); ReleaseDC(s_win, dc);
    MoveWindow(s_text, m, y, w, tr.bottom + S(4), TRUE); y += tr.bottom + S(12);
    int by = r.bottom - m - bh; 
    MoveWindow(s_quit, r.right - m - S(100), by, S(100), bh, TRUE); MoveWindow(s_go, r.right - m - S(100) - S(8) - S(150), by, S(150), bh, TRUE);
    MoveWindow(s_skip, m, by, S(150), bh, TRUE); by -= S(32);
    MoveWindow(s_link, m, by, w, S(22), TRUE); by -= S(4);
    MoveWindow(s_note, m, by - S(44), w, S(18), TRUE); MoveWindow(s_bar, m, by - S(24), w, S(16), TRUE);
    if (s_busy) by -= S(48);
    MoveWindow(s_list, m, y, w, by - S(4) - y, TRUE);
}
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    switch (m) {
    case WM_COMMAND:
        if (s_busy && LOWORD(w) != ID_QUIT) return 0;
        switch (LOWORD(w)) {
        case ID_GO: if (s_scan.st == GS_READY) { s_result = 1; DestroyWindow(h); } else start(J_APPLY); break;
        case ID_SKIP: if (s_playable) { s_result = 1; DestroyWindow(h); } break;
        case ID_BROWSE: browse(); break;
        case ID_QUIT: case IDCANCEL: SendMessageA(h, WM_CLOSE, 0, 0); break;
        }
        return 0;
    case WM_STEP: SendMessageA(s_bar, PBM_SETPOS, (WPARAM)s_pct, 0); { char t[300]; GetWindowTextA(s_note, t, sizeof t); if (strcmp(t, s_what)) SetWindowTextA(s_note, s_what); } return 0;
    case WM_DONE:
        s_busy = 0; EnableWindow(s_browse, TRUE); EnableWindow(s_quit, TRUE);
        if (s_job == J_SCAN) {
            show_found();
            if (s_scan.st == GS_READY) { inst_set_done(s_game); s_result = 1; DestroyWindow(h); }      /* nothing to ask */
            return 0;
        }
        if (!s_ok) { MessageBoxA(h, s_err, "Ringmaster", MB_ICONERROR); start(J_SCAN); return 0; }
        if (SendMessageA(s_link, BM_GETCHECK, 0, 0) == BST_CHECKED) make_shortcut(s_game);
        if (s_err[0]) MessageBoxA(h, s_err, "Ringmaster", MB_ICONWARNING);
        {
            char mine[MAX_PATH + 32], t[MAX_PATH + 600];
            snprintf(mine, sizeof mine, "%s\\Ringmaster.exe", s_game);
            int n = snprintf(t, sizeof t, "Done. The game is at version 1.13 with Ringmaster.\n\nThe launcher opens next: press Play there to start, or look through the settings first.");
            if (GetFileAttributesA(mine) != INVALID_FILE_ATTRIBUTES && !same_file(mine, s_exe))        /* never when this is the game folder's own copy */
                snprintf(t + n, sizeof t - n, "\n\nRingmaster is now in your game folder, so you no longer need the file you downloaded. You can delete it:\n%s", s_exe);
            MessageBoxA(h, t, "Ringmaster", MB_ICONINFORMATION);
        }
        s_result = 1; DestroyWindow(h);
        return 0;
    case WM_CLOSE: if (s_busy && s_job == J_APPLY) return 0; s_result = 0; DestroyWindow(h); return 0;      /* never in the middle */
    case WM_DESTROY: PostQuitMessage(0); return 0;
    case WM_CTLCOLORSTATIC: SetBkColor((HDC)w, GetSysColor(COLOR_BTNFACE)); SetTextColor((HDC)w, GetSysColor(COLOR_BTNTEXT)); return (LRESULT)GetSysColorBrush(COLOR_BTNFACE);
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps); RECT r; GetClientRect(h, &r);
        if (s_banner) {
            BITMAP b; GetObjectA(s_banner, sizeof b, &b); HDC mem = CreateCompatibleDC(dc); HGDIOBJ old = SelectObject(mem, s_banner); int bw = r.right - 2 * S(10);
            SetStretchBltMode(dc, HALFTONE); SetBrushOrgEx(dc, 0, 0, NULL); StretchBlt(dc, S(10), S(10), bw, bw * b.bmHeight / b.bmWidth, mem, 0, 0, b.bmWidth, b.bmHeight, SRCCOPY); SelectObject(mem, old); DeleteDC(mem);
        }
        EndPaint(h, &ps); return 0; }
    }
    return DefWindowProcA(h, m, w, l);
}
static HWND ctl(const char *cls, const char *t, DWORD st, int id) { HWND c = CreateWindowExA(!strcmp(cls, "EDIT") ? WS_EX_CLIENTEDGE : 0, cls, t, WS_CHILD | st, 0, 0, 10, 10, s_win, (HMENU)(INT_PTR)id, s_inst, NULL); SendMessageA(c, WM_SETFONT, (WPARAM)s_font, 0); return c; }
static int window(const char *dir)
{
    INITCOMMONCONTROLSEX icc = { sizeof icc, ICC_PROGRESS_CLASS | ICC_STANDARD_CLASSES }; InitCommonControlsEx(&icc); OleInitialize(NULL);
    POINT at; GetCursorPos(&at); HMONITOR mon = MonitorFromPoint(at, MONITOR_DEFAULTTOPRIMARY); MONITORINFO mi; memset(&mi, 0, sizeof mi); mi.cbSize = sizeof mi; GetMonitorInfoA(mon, &mi);
    WNDCLASSA wc; memset(&wc, 0, sizeof wc); wc.lpfnWndProc = proc; wc.hInstance = s_inst; wc.lpszClassName = "RmSetup"; wc.hCursor = LoadCursor(NULL, IDC_ARROW); wc.hbrBackground = GetSysColorBrush(COLOR_BTNFACE); wc.hIcon = LoadIconA(s_inst, MAKEINTRESOURCEA(1));
    RegisterClassA(&wc);
    DWORD st = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN; char title[80]; snprintf(title, sizeof title, "Ringmaster %s setup", g_pack_version);
    s_win = CreateWindowExA(WS_EX_CONTROLPARENT, "RmSetup", title, st, mi.rcWork.left, mi.rcWork.top, 100, 100, NULL, NULL, s_inst, NULL);
    if (!s_win) return 0;
    UINT (WINAPI *gd)(HWND) = (void *)GetProcAddress(GetModuleHandleA("user32.dll"), "GetDpiForWindow"); if (gd && gd(s_win)) s_dpi = gd(s_win); else { HDC dc = GetDC(NULL); s_dpi = (UINT)GetDeviceCaps(dc, LOGPIXELSY); ReleaseDC(NULL, dc); }
    LOGFONTA lf; memset(&lf, 0, sizeof lf); lf.lfHeight = -MulDiv(9, (int)s_dpi, 72); lf.lfQuality = CLEARTYPE_QUALITY; strcpy(lf.lfFaceName, "Segoe UI"); s_font = CreateFontIndirectA(&lf); lf.lfHeight = -MulDiv(14, (int)s_dpi, 72); lf.lfWeight = FW_SEMIBOLD; s_big = CreateFontIndirectA(&lf);
    s_banner = LoadImageA(s_inst, MAKEINTRESOURCEA(2), IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION);
    s_head = ctl("STATIC", "", WS_VISIBLE, 0); SendMessageA(s_head, WM_SETFONT, (WPARAM)s_big, 0);
    s_dir = ctl("STATIC", "", WS_VISIBLE | SS_PATHELLIPSIS | SS_NOPREFIX, 0); s_browse = ctl("BUTTON", "Browse...", WS_VISIBLE | WS_TABSTOP, ID_BROWSE); s_text = ctl("STATIC", "", WS_VISIBLE | SS_NOPREFIX | SS_EDITCONTROL, 0);
    s_list = ctl("EDIT", "", WS_VSCROLL | WS_TABSTOP | ES_MULTILINE | ES_READONLY, 0); s_note = ctl("STATIC", "", 0, 0); s_bar = ctl(PROGRESS_CLASSA, "", 0, 0);
    s_link = ctl("BUTTON", "Put a shortcut on the desktop", WS_TABSTOP | BS_AUTOCHECKBOX, ID_LINK); s_skip = ctl("BUTTON", "Not now", WS_TABSTOP, ID_SKIP);
    s_go = ctl("BUTTON", "Update the game", WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON, ID_GO); s_quit = ctl("BUTTON", "Close", WS_VISIBLE | WS_TABSTOP, ID_QUIT);
    char lp[MAX_PATH]; SendMessageA(s_link, BM_SETCHECK, link_path(lp) && inst_done_build(dir) == 0 ? BST_CHECKED : BST_UNCHECKED, 0);
    RECT r = { 0, 0, S(600), S(610) }; int wh = mi.rcWork.bottom - mi.rcWork.top; AdjustWindowRectEx(&r, st, FALSE, WS_EX_CONTROLPARENT); int W = r.right - r.left, H = r.bottom - r.top; if (H > wh) H = wh;
    SetWindowPos(s_win, NULL, mi.rcWork.left + (mi.rcWork.right - mi.rcWork.left - W) / 2, mi.rcWork.top + (wh - H) / 2, W, H, SWP_NOZORDER);
    place(); ShowWindow(s_win, SW_SHOW); set_dir(dir);
    MSG m; while (GetMessageA(&m, NULL, 0, 0) > 0) if (!IsDialogMessageA(s_win, &m)) { TranslateMessage(&m); DispatchMessageA(&m); }
    OleUninitialize();
    return s_result == 1;
}

int setup_run(HINSTANCE inst, const char *cmd, const char *exe)
{
    char p[MAX_PATH + 32], ren[128], px[128], dir[MAX_PATH] = "";
    s_inst = inst; snprintf(s_exe, sizeof s_exe, "%s", exe);
    if (!pack_open(exe)) return 1;                      /* a test build: only the launcher */
    while (*cmd == ' ') cmd++;
    if (!strncmp(cmd, "-apply ", 7) || !strncmp(cmd, "-undo ", 6)) ExitProcess((UINT)elevated(cmd));
    if (inst_is_game(g_game)) {
        module_versions(ren, sizeof ren, px, sizeof px);
        snprintf(p, sizeof p, "%s\\KPCPatch.rez", g_game);
        if (inst_done_build(g_game) == (int)g_pack_build && strstr(ren, "Ringmaster") && strstr(px, "proxy") && GetFileAttributesA(p) != INVALID_FILE_ATTRIBUTES) return 1;
        snprintf(dir, sizeof dir, "%s", g_game);
    } else inst_find(dir, sizeof dir);
    if (!window(dir)) return 0;
    snprintf(p, sizeof p, "%s\\Ringmaster.exe", s_game);
    if (same_file(p, exe) || GetFileAttributesA(p) == INVALID_FILE_ATTRIBUTES) { snprintf(g_game, sizeof g_game, "%s", s_game); return 1; }
    char c[MAX_PATH + 60]; STARTUPINFOA si; PROCESS_INFORMATION pi; memset(&si, 0, sizeof si); si.cb = sizeof si; snprintf(c, sizeof c, "\"%s\" -settings", p);     /* the installed copy takes over */
    if (CreateProcessA(NULL, c, NULL, NULL, FALSE, 0, NULL, s_game, &si, &pi)) { CloseHandle(pi.hThread); CloseHandle(pi.hProcess); return 0; }
    snprintf(g_game, sizeof g_game, "%s", s_game);
    return 1;
}

int setup_remove(HWND owner)
{
    char err[700] = "", lp[MAX_PATH]; int ok;
    if (!inst_can_undo(g_game)) { MessageBoxA(owner, "There is no backup from before Ringmaster in this folder, so there is nothing to put back.\n\n(It is made by Ringmaster's setup. If you copied the files in yourself, put your own backup back.)", "Ringmaster", MB_ICONINFORMATION); return 0; }
    if (MessageBoxA(owner, "Put the game back as it was before Ringmaster?\n\nThe original files return, and Ringmaster's files and settings are removed. Saved games stay, but games saved since then may not load in an older version.",
                    "Ringmaster", MB_OKCANCEL | MB_ICONQUESTION | MB_DEFBUTTON2) != IDOK) return 0;
    s_win = owner; if (!s_exe[0]) GetModuleFileNameA(NULL, s_exe, sizeof s_exe);
    ok = CAN_WRITE(g_game) ? inst_undo(g_game, err, sizeof err) : run_elevated("-undo", g_game, NULL, err, sizeof err);
    if (!ok) { MessageBoxA(owner, err, "Ringmaster", MB_ICONERROR); return 0; }
    if (link_path(lp)) DeleteFileA(lp);
    MessageBoxA(owner, "The game is as it was before Ringmaster.\n\nYou can delete Ringmaster.exe from the game folder now. The backup stays in \"Ringmaster backups\".", "Ringmaster", MB_ICONINFORMATION);
    return 1;
}
