// SPDX-License-Identifier: GPL-3.0-only
// The emulator uses simulated time and an in-memory flash. It has no
// system handles. Fail closed for libc paths outside that environment.
#include "device.h"
typedef struct w2c_wasi__snapshot__preview1 System;
u32 w2c_wasi__snapshot__preview1_clock_time_get(System* s,u32 a,u64 b,u32 off) {
    w2c_fm* fm = (w2c_fm*)s;
    if (off + 8ULL > fm->w2c_memory.size) return 21;
    for (int i=0;i<8;++i) fm->w2c_memory.data[off+i]=0;
    return 0;
}
u32 w2c_wasi__snapshot__preview1_fd_close(System* s,u32 a) { return 8; }
u32 w2c_wasi__snapshot__preview1_fd_fdstat_get(System* s,u32 a,u32 b) { return 8; }
u32 w2c_wasi__snapshot__preview1_fd_seek(System* s,u32 a,u64 b,u32 c,u32 d) { return 8; }
u32 w2c_wasi__snapshot__preview1_fd_write(System* s,u32 a,u32 b,u32 c,u32 d) { return 8; }
u32 w2c_wasi__snapshot__preview1_poll_oneoff(System* s,u32 a,u32 b,u32 c,u32 d) { return 52; }
void w2c_wasi__snapshot__preview1_proc_exit(System* s,u32 code) { wasm_rt_trap(WASM_RT_TRAP_UNREACHABLE); }
