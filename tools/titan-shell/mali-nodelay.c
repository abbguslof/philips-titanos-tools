/*
 * mali-nodelay: LD_PRELOAD shim for the WPE runtime on the TPN256E TV.
 *
 * The TV's Mali Wayland winsys (libmali.so, r47p0 Novatek build) prints
 * "[<prog>: MALI-EXP] delay 10ms" and calls usleep(10000) on every buffer swap,
 * unconditionally.  That caps any EGL client well below the panel rate.  This shim
 * drops exactly that sleep and that message; every other usleep()/printf() call goes
 * through unchanged.
 *
 * The sleep is recognised by its caller: usleep(10000) from the one call site found by
 * disassembly, checked by offset and by the instruction bytes there.  In any other
 * build of the library they will not match and nothing changes.  MALI_NODELAY=0 turns
 * the shim off.  The vendor may have put the sleep there for a reason: if tearing or
 * corruption shows up under load, try with the shim off first.
 */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

/* Return address (Thumb bit set) of the usleep call in display_window_buffer. */
#define MALI_SWAP_USLEEP_RETURN 0x133c7dU

static int enabled(void) {
    static int state = -1;
    if (state < 0) {
        const char *value = getenv("MALI_NODELAY");
        state = !(value && strcmp(value, "0") == 0);
    }
    return state;
}

/* The eight bytes of "movw r0, #10000; blx usleep" that end at that return address. */
static const unsigned char mali_swap_usleep_code[8] = { 0x42, 0xf2, 0x10, 0x70, 0x28, 0xf7, 0xe4, 0xec };

/* True when caller is that one call site.  The library is identified by the code at
 * the call site, not by its file name (it is loaded under several names), and the
 * verdict is remembered per library base. */
static int is_mali_swap_sleep(void *caller) {
    static uintptr_t known_base, rejected_base;
    Dl_info info;
    if (!dladdr(caller, &info) || !info.dli_fbase) return 0;
    uintptr_t base = (uintptr_t)info.dli_fbase;
    if ((uintptr_t)caller - base != MALI_SWAP_USLEEP_RETURN) return 0;
    if (base == known_base) return 1;
    if (base == rejected_base) return 0;
    /* caller is inside this mapping, so the eight bytes before it are readable. */
    const unsigned char *code = (const unsigned char *)(((uintptr_t)caller & ~(uintptr_t)1) - sizeof mali_swap_usleep_code);
    if (memcmp(code, mali_swap_usleep_code, sizeof mali_swap_usleep_code) == 0) {
        known_base = base;
        return 1;
    }
    rejected_base = base;
    return 0;
}

int usleep(useconds_t usec) {
    static int (*real_usleep)(useconds_t);
    if (usec == 10000 && enabled() && is_mali_swap_sleep(__builtin_return_address(0)))
        return 0;
    if (!real_usleep) real_usleep = (int (*)(useconds_t))dlsym(RTLD_NEXT, "usleep");
    if (real_usleep) return real_usleep(usec);
    /* No next usleep to call: still sleep, or callers' wait loops would spin. */
    struct timespec request = { (time_t)(usec / 1000000), (long)(usec % 1000000) * 1000 };
    return nanosleep(&request, NULL);
}

int printf(const char *format, ...) {
    if (format && enabled() && strncmp(format, "[%s: MALI-EXP] delay", 20) == 0) return 0;
    va_list args;
    va_start(args, format);
    int written = vprintf(format, args);
    va_end(args);
    return written;
}
