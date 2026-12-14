#include "coalesce.h"

#define CO_MAX_PENDING 16

typedef struct { int used; co_event ev; } pending_t;

static int flush(pending_t *p, int np, co_event *out, int n, int cap)
{
    for (int i = 0; i < np && n < cap; i++) {
        if (p[i].used && (int32_t)p[i].ev.dwData != 0) out[n++] = p[i].ev;
        p[i].used = 0;
    }
    return n;
}

int co_coalesce(const co_event *in, int n_in, co_event *out, int out_cap,
                co_is_axis_fn is_axis, void *ctx)
{
    pending_t pend[CO_MAX_PENDING];
    int np = 0, n = 0;
    for (int i = 0; i < CO_MAX_PENDING; i++) pend[i].used = 0;

    for (int i = 0; i < n_in; i++) {
        const co_event *e = &in[i];
        if (is_axis(e->dwOfs, ctx)) {
            int k;
            for (k = 0; k < np; k++) if (pend[k].ev.dwOfs == e->dwOfs) break;
            if (k == np) {
                if (np == CO_MAX_PENDING) {          /* too many distinct axes: flush, restart */
                    n = flush(pend, np, out, n, out_cap); np = 0; k = 0;
                }
                np++;
                pend[k].used = 1;
                pend[k].ev = *e;
                pend[k].ev.dwData = 0;
            } else if (!pend[k].used) {
                pend[k].used = 1;
                pend[k].ev = *e;
                pend[k].ev.dwData = 0;
            }
            pend[k].ev.dwData = (uint32_t)((int32_t)pend[k].ev.dwData + (int32_t)e->dwData);
            pend[k].ev.dwTimeStamp = e->dwTimeStamp;
            pend[k].ev.dwSequence = e->dwSequence;
        } else {
            n = flush(pend, np, out, n, out_cap); np = 0;
            if (n < out_cap) out[n++] = *e;
        }
    }
    return flush(pend, np, out, n, out_cap);
}
