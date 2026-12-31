#pragma once
/* Called on the sole startup thread, before creating host controller threads.
 * A nonzero result refuses startup. SDK semantics and game-read checks remain
 * unchanged; the guard only serializes callers in this payload process. */
int vfx_host_io_start(void);
