#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdint.h>
#include <time.h>
#include "cd.h"
#include "fixed.h"
static double now(void){ struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return t.tv_sec + t.tv_nsec*1e-9; }
int main(void)
{
    int dims[] = {4, 8, 16, 64};
    printf("  products per second (one x*y of n components), -O2, this machine, single thread\n");
    printf("  %4s  %14s  %14s  %14s  %14s\n", "n", "double cd_mul", "double table", "fx16 table", "fx32 table");
    for (int d = 0; d < 4; d++) {
        int n = dims[d];
        static signed char tbl[64*64];
        static cd_real x[64], y[64], o[64];
        static int32_t a16[64], b16[64], o16[64];
        static int64_t a32[64], b32[64], o32[64];
        cd_sign_table(tbl, n);
        for (int i = 0; i < n; i++) { x[i] = 0.01*(i+1); y[i] = 0.02*(n-i); a16[i] = (int32_t)(x[i]*65536); b16[i] = (int32_t)(y[i]*65536); a32[i] = (int64_t)(x[i]*4294967296.0); b32[i] = (int64_t)(y[i]*4294967296.0); }
        long reps = 40000000L / ((long)n * n) + 200; double t0, t1, r[4]; volatile double sink = 0; int sat = 0;
        t0 = now(); for (long k = 0; k < reps; k++) { cd_mul(o, x, y, n); x[0] += o[1]*1e-30; } t1 = now(); r[0] = reps/(t1-t0); sink += o[0];
        t0 = now(); for (long k = 0; k < reps; k++) { cd_mul_tab(o, x, y, n, tbl); x[0] += o[1]*1e-30; } t1 = now(); r[1] = reps/(t1-t0); sink += o[0];
        t0 = now(); for (long k = 0; k < reps; k++) { fx16cd_mul(o16, a16, b16, n, tbl, &sat); a16[0] ^= (o16[1] & 1); } t1 = now(); r[2] = reps/(t1-t0); sink += o16[0];
        t0 = now(); for (long k = 0; k < reps; k++) { fx32cd_mul(o32, a32, b32, n, tbl, &sat); a32[0] ^= (o32[1] & 1); } t1 = now(); r[3] = reps/(t1-t0); sink += (double)o32[0];
        printf("  %4d  %14.3g  %14.3g  %14.3g  %14.3g   (fx16 = %.1fx slower than double table, fx32 = %.1fx)\n", n, r[0], r[1], r[2], r[3], r[1]/r[2], r[1]/r[3]);
    }
    return 0;
}
