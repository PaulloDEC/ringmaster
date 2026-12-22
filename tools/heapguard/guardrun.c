/* Starts a program with guard.dll loaded before its first instruction. See guard.c. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
int main(void)
{
    char *c = GetCommandLineA(); int q = 0; while (*c && (q || *c != ' ')) { if (*c == '"') q = !q; c++; } while (*c == ' ') c++;
    STARTUPINFOA si = { sizeof si }; PROCESS_INFORMATION pi; char cmd[4096]; snprintf(cmd, sizeof cmd, "%s", c);
    if (!CreateProcessA(NULL, cmd, NULL, NULL, FALSE, CREATE_SUSPENDED, NULL, NULL, &si, &pi)) { printf("start failed %lu\n", GetLastError()); return 1; }
    void *m = VirtualAllocEx(pi.hProcess, NULL, 4096, MEM_COMMIT, PAGE_READWRITE); WriteProcessMemory(pi.hProcess, m, "guard.dll", 10, NULL);
    HANDLE t = CreateRemoteThread(pi.hProcess, NULL, 0, (LPTHREAD_START_ROUTINE)(void *)GetProcAddress(GetModuleHandleA("kernel32.dll"), "LoadLibraryA"), m, 0, NULL);
    WaitForSingleObject(t, 20000); DWORD r = 0; GetExitCodeThread(t, &r); printf("guard.dll %s\n", r ? "loaded" : "NOT loaded"); ResumeThread(pi.hThread); WaitForSingleObject(pi.hProcess, INFINITE); return 0;
}
