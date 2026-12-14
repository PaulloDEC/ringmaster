/* Mouse event coalescing - pure logic, no Windows calls, so it can be unit
 * tested on its own.
 *
 * Input: a run of DirectInput buffered events in arrival order.
 * Output: the same run with consecutive axis events merged, one event per axis
 * offset, summed. Any non-axis event (a button) first flushes the pending
 * axis sums, then is copied through, so button presses keep their position
 * relative to movement. Merged events take the timestamp and sequence number
 * of the last event that was merged into them.
 */
#ifndef KPC_COALESCE_H
#define KPC_COALESCE_H

#include <stdint.h>

typedef struct {            /* layout-identical to DIDEVICEOBJECTDATA */
    uint32_t dwOfs;
    uint32_t dwData;
    uint32_t dwTimeStamp;
    uint32_t dwSequence;
} co_event;

/* is_axis(ofs, ctx) tells the coalescer which offsets are relative axes. */
typedef int (*co_is_axis_fn)(uint32_t ofs, void *ctx);

/* Returns number of events written to out (never more than n_in, never more than out_cap). */
int co_coalesce(const co_event *in, int n_in, co_event *out, int out_cap,
                co_is_axis_fn is_axis, void *ctx);

#endif
