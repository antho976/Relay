// Who held the memory when most was held: for a program built with -DMEM_PEAK -fno-omit-frame-pointer, by hand (peaks.py does it), never the one in use.
// Every block remembers the calls it was asked from. Each time more is held than ever, by a thirtieth, what each such row of calls holds is written into
// $PEAK_TO.<process>: bytes, blocks, and the places in the program, innermost first. peaks.py names them.
#pragma once
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
enum { PEAK_DEEP = 22, PEAK_ROWS = 1 << 16 };
typedef struct { _Atomic uint64_t key; atomic_llong bytes, blocks; void *at[PEAK_DEEP]; } PeakRow;
static PeakRow peak_rows[PEAK_ROWS];
static atomic_llong peak_now, peak_told = 64 << 20;
static pthread_mutex_t peak_lock = PTHREAD_MUTEX_INITIALIZER;
extern const char __executable_start[], etext[];
static void peak_tell(long long now_) {
    const char *to = getenv("PEAK_TO");
    char name[4096];
    pthread_mutex_lock(&peak_lock);
    if (to && now_ > atomic_load(&peak_told) + atomic_load(&peak_told) / 30) {
        atomic_store(&peak_told, now_);
        snprintf(name, sizeof name, "%s.%d", to, (int)getpid());
        FILE *f = fopen(name, "w");
        if (f) {
            fprintf(f, "%lld\n", now_);
            for (size_t i = 0; i < PEAK_ROWS; i++) {
                const long long b = atomic_load(&peak_rows[i].bytes);
                if (b < 1 << 18) continue;
                fprintf(f, "%lld %lld", b, (long long)atomic_load(&peak_rows[i].blocks));
                for (int k = 0; k < PEAK_DEEP && peak_rows[i].at[k]; k++) fprintf(f, " %lx", (unsigned long)((const char *)peak_rows[i].at[k] - __executable_start));
                fprintf(f, "\n");
            }
            fclose(f);
        }
    }
    pthread_mutex_unlock(&peak_lock);
}
static size_t peak_on(size_t bytes) {
    void *at[PEAK_DEEP] = {0}, **frame = __builtin_frame_address(0);
    uint64_t h = 1469598103934665603u;
    for (int k = 0; k < PEAK_DEEP; k++) {
        void **up = frame[0], *back = frame[1];
        if ((const char *)back < __executable_start || (const char *)back >= etext) break;
        at[k] = back;
        h = (h ^ (uintptr_t)back) * 1099511628211u;
        if (up <= frame || (char *)up - (char *)frame > 1 << 24) break;
        frame = up;
    }
    if (!h) h = 1;
    size_t i = h % PEAK_ROWS;
    for (int tries = 0; tries < 4096; tries++, i = (i + 1) % PEAK_ROWS) {
        uint64_t is = atomic_load(&peak_rows[i].key);
        if (!is) { uint64_t none = 0; if (atomic_compare_exchange_strong(&peak_rows[i].key, &none, h)) { memcpy(peak_rows[i].at, at, sizeof at); break; } is = none; }
        if (is == h) break;
    }
    atomic_fetch_add_explicit(&peak_rows[i].bytes, (long long)bytes, memory_order_relaxed);
    atomic_fetch_add_explicit(&peak_rows[i].blocks, 1, memory_order_relaxed);
    const long long now_ = atomic_fetch_add_explicit(&peak_now, (long long)bytes, memory_order_relaxed) + (long long)bytes;
    if (now_ > atomic_load_explicit(&peak_told, memory_order_relaxed) / 30 * 31) peak_tell(now_);
    return i;
}
static void peak_off(size_t i, size_t bytes) {
    atomic_fetch_sub_explicit(&peak_rows[i].bytes, (long long)bytes, memory_order_relaxed);
    atomic_fetch_sub_explicit(&peak_rows[i].blocks, 1, memory_order_relaxed);
    atomic_fetch_sub_explicit(&peak_now, (long long)bytes, memory_order_relaxed);
}
