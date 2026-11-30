/* What the calling thread used, for the frame tests (ISSUES 94). On Linux, from getrusage(RUSAGE_THREAD): user CPU time, system CPU time, minor page faults and
 * involuntary context switches. A run that is over its limit then says whether the time was our code's (user time), the kernel's (system time, page faults)
 * or a descheduled thread's. Elsewhere the numbers are zero and nothing is printed. A test that includes this defines _GNU_SOURCE before any include. */
#ifndef EXHAUST_TEST_THREAD_USAGE_H
#define EXHAUST_TEST_THREAD_USAGE_H

#include <stdio.h>
#if defined(__linux__)
#include <sys/resource.h>
#endif

typedef struct ThreadUsage { double user_ms, sys_ms; long minflt, nivcsw; int ok; } ThreadUsage;

static inline ThreadUsage thread_usage_now(void) {
    ThreadUsage u = {0, 0, 0, 0, 0};
#if defined(__linux__) && defined(RUSAGE_THREAD)
    struct rusage ru;
    if (getrusage(RUSAGE_THREAD, &ru) == 0) {
        u.user_ms = (double)ru.ru_utime.tv_sec * 1000.0 + (double)ru.ru_utime.tv_usec / 1000.0;
        u.sys_ms = (double)ru.ru_stime.tv_sec * 1000.0 + (double)ru.ru_stime.tv_usec / 1000.0;
        u.minflt = ru.ru_minflt; u.nivcsw = ru.ru_nivcsw; u.ok = 1;
    }
#endif
    return u;
}

/* One line: what the thread used between two readings, in total and for each of n frames. */
static inline void thread_usage_print(const char *what, ThreadUsage a, ThreadUsage b, int frames) {
    if (!a.ok || !b.ok || frames < 1) return;
    printf("  thread, %s: user %.1f ms, system %.1f ms, %ld minor faults, %ld preemptions in %d frames (%.2f ms and %.1f faults a frame; the rasterizer is in it)\n", what,
           b.user_ms - a.user_ms, b.sys_ms - a.sys_ms, b.minflt - a.minflt, b.nivcsw - a.nivcsw, frames,
           (b.user_ms - a.user_ms + b.sys_ms - a.sys_ms) / frames, (double)(b.minflt - a.minflt) / frames);
}

#endif
