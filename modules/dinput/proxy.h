/* Shared declarations for the kpc_dinput proxy. */
#ifndef KPC_PROXY_H
#define KPC_PROXY_H

#define CINTERFACE
#define COBJMACROS
#define DIRECTINPUT_VERSION 0x0700
#include <windows.h>
#include <dinput.h>

/* dinput_proxy.c */
void logf_(const char *fmt, ...);
void guid_str(const GUID *g, char *out, size_t n);
double now_ms(void);
extern int g_coalesce;      /* [Proxy] MouseCoalesce */
extern int g_drainLogMax;   /* [Proxy] DrainLogLines */
extern int g_mouseRaw;      /* [Proxy] MouseRaw */

/* device_proxy.c: wrap a freshly created device. Returns the wrapper, or the
 * original pointer unchanged if wrapping isn't possible. kind: 1 mouse, 2 keyboard, 0 other */
LPDIRECTINPUTDEVICEA wrap_device(LPDIRECTINPUTDEVICEA real, int kind);

#endif
