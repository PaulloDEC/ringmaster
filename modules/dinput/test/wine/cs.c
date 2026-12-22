#include <windows.h>
char big[0x1db000];
__declspec(dllexport) char *getbig(void) { return big; }
