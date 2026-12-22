#ifndef _DL_VDSO_CALLS_H
#define _DL_VDSO_CALLS_H

#include <stdint.h>
#include <sys/time.h>
#include <sys/syscall.h>
#include <errno.h>
#include <time.h>

/*
 * vDSO entry points, filled in by ld.so ( ldso/ldso/dl-vdso.c ) before the constructors run
 * and only read afterwards. Read the variables directly instead of calling the
 * _get__dl__vdso_*() getters, which costs a call into ld.so on every clock_gettime(). Weak:
 * the address is NULL when the symbol does not exist ( ld.so without VDSO_SUPPORT ); the
 * static libc defines them as NULL in libc/misc/elf/dl-support.c. The value is NULL when the
 * kernel has no vDSO.
 */
extern void *_dl__vdso_clock_gettime __attribute__((weak));
#if defined(__UCLIBC_USE_TIME64__)
#include "internal/time64_helpers.h"
extern void *_dl__vdso_clock_gettime64 __attribute__((weak));
typedef int (*clock_gettime_func)(clockid_t clock_id, struct __ts64_struct *tp);
#else
typedef int (*clock_gettime_func)(clockid_t clock_id, struct timespec *tp);
#endif

extern int __libc_clock_gettime(clockid_t clock_id, struct timespec *tp);

static __always_inline int __generic_vdso_clock_gettime(clockid_t clock_id, struct timespec *tp);
static __always_inline int __generic_vdso_clock_gettime(clockid_t clock_id, struct timespec *tp)
{
    void *impl = NULL;
#if defined(__UCLIBC_USE_TIME64__)
    if (&_dl__vdso_clock_gettime64 && (impl = _dl__vdso_clock_gettime64)) {
        struct __ts64_struct __ts64;
        int __ret = ((clock_gettime_func)impl)(clock_id, &__ts64);
        if (__ret != 0) {
            __set_errno(-__ret);
            return -1;
        }

        if (tp) {
            tp->tv_sec = __ts64.tv_sec;
            tp->tv_nsec = __ts64.tv_nsec;
        }
        return 0;
    }

    /* fallback to syscall */
    return __libc_clock_gettime(clock_id, tp);
#else
    if (&_dl__vdso_clock_gettime && (impl = _dl__vdso_clock_gettime)) {
        int __ret = ((clock_gettime_func)impl)(clock_id, tp);
        if (__ret != 0) {
            __set_errno(-__ret);
            return -1;
        }

        return 0;
    }

    /* fallback to syscall */
    return __libc_clock_gettime(clock_id, tp);
#endif
}

/*
 * ns / 1000 for any 32-bit ns without a divide ( -Os keeps div / divu ): 274877907 * 1000 =
 * 2^38 + 56, the error term 56 * ns / (1000 * 2^38) stays below 0.001 while the remainder of
 * ns / 1000 is at most 0.999. tv_nsec is always below 10^9.
 */
static __always_inline uint32_t __vdso_ns_to_us(uint32_t ns)
{
    return (uint32_t)(((uint64_t)ns * 274877907u) >> 38);
}

static __always_inline int __generic_vdso_gettimeofday(struct timeval *tv, __timezone_ptr_t tz)
{
    struct timespec ts;
    int __res = __generic_vdso_clock_gettime(CLOCK_REALTIME, &ts);
    if (__res == 0) {
        tv->tv_sec = ts.tv_sec;
        tv->tv_usec = __vdso_ns_to_us(ts.tv_nsec);
    }

    return __res;
}

#endif /* _DL_VDSO_CALLS_H */