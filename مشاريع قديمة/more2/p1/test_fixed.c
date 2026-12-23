/* Tests for fixed.h (output is ASCII English on purpose).
   References: __int128 (a compiler extension, used ONLY here, never in the library) and double.
   The test does not depend on cd_real, so it is valid in the float build too. */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include "fixed.h"

static int g_fail = 0, g_pass = 0;

#define CHECK(cond, msg) do { \
    if (cond) { g_pass++; printf("  [ok]   %s\n", msg); } \
    else      { g_fail++; printf("  [FAIL] %s\n", msg); } \
} while (0)

static char msg[300];

static uint64_t g_s = 0x9E3779B97F4A7C15ULL;
static uint64_t rnd_u64(void)
{
    g_s ^= g_s >> 12; g_s ^= g_s << 25; g_s ^= g_s >> 27;
    return g_s * 0x2545F4914F6CDD1DULL;
}
static double rnd_double(void) { return (double)(rnd_u64() >> 11) / 9007199254740992.0; }

#ifdef __SIZEOF_INT128__
__extension__ typedef __int128 R128;
__extension__ typedef unsigned __int128 RU128;

static RU128 ru(fx_u128 v) { return ((RU128)v.hi << 64) | v.lo; }
static fx_u128 mk_u(RU128 v) { fx_u128 r; r.hi = (uint64_t)(v >> 64); r.lo = (uint64_t)v; return r; }
static R128 rs(fx_i128 v) { return (R128)(((RU128)(uint64_t)v.hi << 64) | v.lo); }
static fx_i128 mk_s(R128 v) { RU128 u = (RU128)v; fx_i128 r; r.lo = (uint64_t)u; r.hi = (int64_t)(uint64_t)(u >> 64); return r; }

/* exact references used by the per-format template */
static int64_t ref_clamp(RU128 m, int neg, int64_t max, int *sat)
{
    if (m > (RU128)max) { (*sat)++; return neg ? -max : max; }
    return neg ? -(int64_t)m : (int64_t)m;
}
static int64_t ref_round_shift(R128 v, int k, int64_t max, int *sat)
{
    int neg = v < 0;
    RU128 m = neg ? (RU128)(-v) : (RU128)v;
    m = (m + ((RU128)1 << (k - 1))) >> k;
    return ref_clamp(m, neg, max, sat);
}
static int64_t ref_mul(int64_t a, int64_t b, int k, int64_t max, int *sat)
{
    return ref_round_shift((R128)a * (R128)b, k, max, sat);
}
static int64_t ref_add(int64_t a, int64_t b, int64_t max, int *sat)
{
    R128 s = (R128)a + (R128)b;
    int neg = s < 0;
    return ref_clamp(neg ? (RU128)(-s) : (RU128)s, neg, max, sat);
}
static int64_t ref_div(int64_t a, int64_t b, int k, int64_t max, int *sat)
{
    int neg = (a < 0) != (b < 0);
    RU128 n = (RU128)(a < 0 ? -(R128)a : (R128)a) << k;
    RU128 d = (RU128)(b < 0 ? -(R128)b : (R128)b);
    RU128 q = n / d, r = n % d;
    if (r * 2 >= d) q++;
    return ref_clamp(q, neg, max, sat);
}
static RU128 ref_isqrt(RU128 n)               /* floor sqrt by binary search, independent of the library */
{
    RU128 lo = 0, hi = (RU128)1 << 64;        /* answer in [0, 2^64) */
    while (hi - lo > 1) {
        RU128 mid = lo + (hi - lo) / 2;
        if (mid * mid <= n) lo = mid; else hi = mid;
    }
    return lo;
}
static int64_t ref_sqrt(int64_t a, int k, int64_t max, int *sat)
{
    RU128 n = (RU128)a << k, r = ref_isqrt(n);
    if (n - r * r > r) r++;                   /* nearest integer: sqrt(n) > r + 1/2 */
    return ref_clamp(r, 0, max, sat);
}

static RU128 rnd_u128_bits(int bits)          /* random value with at most `bits` bits */
{
    RU128 v = ((RU128)rnd_u64() << 64) | rnd_u64();
    if (bits < 128) v &= (((RU128)1 << bits) - 1);
    return v;
}

static void test_i128_primitives(void)
{
    printf("1) Portable 128-bit integer arithmetic against __int128\n");

    /* unsigned 64x64 -> 128 */
    {
        uint64_t edge[] = {0, 1, 2, 3, 0xFFFFFFFFu, 0x100000000ULL, 0x100000001ULL,
                           0x7FFFFFFFFFFFFFFFULL, 0x8000000000000000ULL, 0xFFFFFFFFFFFFFFFFULL};
        long bad = 0, total = 0;
        for (int i = 0; i < 10; i++) for (int j = 0; j < 10; j++) {
            uint64_t hi, lo;
            fx_mulu64(edge[i], edge[j], &hi, &lo);
            if ((((RU128)hi << 64) | lo) != (RU128)edge[i] * edge[j]) bad++;
            total++;
        }
        for (int k = 0; k < 200000; k++) {
            uint64_t a = rnd_u64() >> (rnd_u64() % 64), b = rnd_u64() >> (rnd_u64() % 64), hi, lo;
            fx_mulu64(a, b, &hi, &lo);
            if ((((RU128)hi << 64) | lo) != (RU128)a * b) bad++;
            total++;
        }
        snprintf(msg, sizeof msg, "unsigned 64x64 -> 128 multiply: %ld products incl. 0, 1, 2^32 +- 1, 2^63, 2^64-1 (%ld wrong)", total, bad);
        CHECK(bad == 0, msg);
    }
    /* signed */
    {
        int64_t edge[] = {0, 1, -1, 2, -2, INT64_MAX, INT64_MIN, INT64_MAX - 1, INT64_MIN + 1,
                          (int64_t)1 << 32, -((int64_t)1 << 32), ((int64_t)1 << 32) - 1, -(((int64_t)1 << 32) - 1)};
        long bad = 0, total = 0;
        for (int i = 0; i < 13; i++) for (int j = 0; j < 13; j++) {
            if (rs(fx_mul_i64(edge[i], edge[j])) != (R128)edge[i] * (R128)edge[j]) bad++;
            total++;
        }
        for (int k = 0; k < 200000; k++) {
            int64_t a = (int64_t)rnd_u64() >> (rnd_u64() % 64), b = (int64_t)rnd_u64() >> (rnd_u64() % 64);
            if (rs(fx_mul_i64(a, b)) != (R128)a * (R128)b) bad++;
            total++;
        }
        snprintf(msg, sizeof msg, "signed 64x64 -> 128 multiply: %ld products incl. INT64_MIN and INT64_MAX (%ld wrong)", total, bad);
        CHECK(bad == 0, msg);
    }
    /* add, negate, saturating add */
    {
        long bad = 0;
        for (int k = 0; k < 100000; k++) {
            R128 a = (R128)rnd_u128_bits(100) - ((R128)1 << 99), b = (R128)rnd_u128_bits(100) - ((R128)1 << 99);
            if (rs(fx_i128_add(mk_s(a), mk_s(b))) != a + b) bad++;
            if (rs(fx_i128_neg(mk_s(a))) != -a) bad++;
        }
        snprintf(msg, sizeof msg, "128-bit add and negate on 100000 random values (%ld wrong)", bad);
        CHECK(bad == 0, msg);

        fx_i128 mx; mx.lo = UINT64_MAX; mx.hi = INT64_MAX;
        fx_i128 one = fx_i128_from_i64(1);
        fx_i128 nmx = fx_i128_neg(mx);
        fx_i128 up = fx_i128_add_sat(mx, one);                            /* 2^127 overflows       */
        fx_i128 exact_min = fx_i128_add_sat(nmx, fx_i128_from_i64(-1));   /* -2^127 is representable */
        fx_i128 dn = fx_i128_add_sat(nmx, fx_i128_from_i64(-2));          /* -2^127 - 1 overflows  */
        CHECK(rs(up) == rs(mx) && rs(dn) == rs(nmx) && rs(exact_min) == -rs(mx) - 1,
              "saturating 128-bit add: +overflow and -overflow clamp at +-(2^127 - 1); exactly -2^127 is kept (no overflow there)");
    }
    /* rounded shift with saturation */
    {
        long bad = 0;
        for (int k = 0; k < 200000; k++) {
            R128 v = (R128)rnd_u128_bits(70 + (int)(rnd_u64() % 57)) - ((R128)1 << 69);
            int shift = (rnd_u64() & 1) ? 16 : 32;
            int64_t max = (rnd_u64() & 1) ? (int64_t)INT32_MAX : INT64_MAX;
            int s1 = 0, s2 = 0;
            int64_t e = ref_round_shift(v, shift, max, &s1);
            int64_t r = fx_round_shift_sat(mk_s(v), shift, max, &s2);
            if (e != r || s1 != s2) bad++;
        }
        snprintf(msg, sizeof msg, "round-to-nearest shift with saturation on 200000 random 128-bit values, shifts 16 and 32 (%ld wrong)", bad);
        CHECK(bad == 0, msg);
    }
    /* division */
    {
        long bad = 0, bad_round = 0;
        for (int k = 0; k < 100000; k++) {
            RU128 n = rnd_u128_bits(1 + (int)(rnd_u64() % 128));
            RU128 d = rnd_u128_bits(1 + (int)(rnd_u64() % 126));
            if (d == 0) d = 1;
            fx_u128 q, r;
            fx_divmod_u128(mk_u(n), mk_u(d), &q, &r);
            if (ru(q) != n / d || ru(r) != n % d) bad++;
            RU128 rq = n / d, rr = n % d;
            if (rr * 2 >= d) rq++;
            if (ru(fx_div_round_u128(mk_u(n), mk_u(d))) != rq) bad_round++;
        }
        snprintf(msg, sizeof msg, "128/128 division: quotient and remainder (%ld wrong), rounded quotient (%ld wrong), 100000 random cases", bad, bad_round);
        CHECK(bad == 0 && bad_round == 0, msg);
    }
    /* integer square root */
    {
        long bad = 0, bad_round = 0;
        RU128 specials[] = {0, 1, 2, 3, 4, 8, 9, 15, 16, ((RU128)1 << 64) - 1, (RU128)1 << 64, (RU128)1 << 126, ((RU128)1 << 127) - 1};
        for (int i = 0; i < 13; i++) {
            RU128 n = specials[i];
            uint64_t r = fx_isqrt_u128(mk_u(n));
            if ((RU128)r * r > n || (RU128)(r + 1) * (r + 1) <= n) bad++;
        }
        for (int k = 0; k < 100000; k++) {
            RU128 n = rnd_u128_bits(1 + (int)(rnd_u64() % 127));
            uint64_t r = fx_isqrt_u128(mk_u(n));
            if ((RU128)r * r > n || (RU128)(r + 1) * (r + 1) <= n) bad++;
            RU128 m = rnd_u128_bits(1 + (int)(rnd_u64() % 120));
            uint64_t rr = fx_isqrt_round_u128(mk_u(m));
            if (m == 0) { if (rr != 0) bad_round++; continue; }
            RU128 lo = (RU128)(2 * (RU128)rr - 1), hi = (RU128)(2 * (RU128)rr + 1);
            if (!(lo * lo <= 4 * m && 4 * m < hi * hi)) bad_round++;
        }
        snprintf(msg, sizeof msg, "integer square root: floor property r^2 <= n < (r+1)^2 (%ld wrong); rounded to nearest (%ld wrong)", bad, bad_round);
        CHECK(bad == 0 && bad_round == 0, msg);
    }
}
#endif

/* ---------- instantiate the per-format tests ---------- */

#define FXTT_P    fx16
#define FXTT_PCD  fx16cd
#define FXTT_T    int32_t
#define FXTT_FRAC 16
#define FXTT_MAX  ((int64_t)INT32_MAX)
#define FXTT_NAME "fx16"
#include "fixed_tests_tpl.h"
#undef FXTT_P
#undef FXTT_PCD
#undef FXTT_T
#undef FXTT_FRAC
#undef FXTT_MAX
#undef FXTT_NAME

#define FXTT_P    fx32
#define FXTT_PCD  fx32cd
#define FXTT_T    int64_t
#define FXTT_FRAC 32
#define FXTT_MAX  INT64_MAX
#define FXTT_NAME "fx32"
#include "fixed_tests_tpl.h"
#undef FXTT_P
#undef FXTT_PCD
#undef FXTT_T
#undef FXTT_FRAC
#undef FXTT_MAX
#undef FXTT_NAME

static void test_cross_format(void)
{
    printf("4) Consistency between Q16.16 and Q32.32, and memory\n");
    static signed char tbl[16 * 16];
    cd_sign_table(tbl, 16);
    int sat = 0;
    long bad = 0, bad_conv = 0;
    int worst = 0;
    for (int k = 0; k < 300; k++) {
        int32_t x[16], y[16], p16[16];
        int64_t X[16], Y[16], P[16];
        for (int i = 0; i < 16; i++) {
            x[i] = (int32_t)((int64_t)(rnd_u64() % 131073) - 65536);        /* [-1, 1] */
            y[i] = (int32_t)((int64_t)(rnd_u64() % 131073) - 65536);
            X[i] = fx32_from_fx16(x[i]); Y[i] = fx32_from_fx16(y[i]);
            if (fx16_from_fx32(X[i], &sat) != x[i]) bad_conv++;              /* round trip is exact */
        }
        fx16cd_mul(p16, x, y, 16, tbl, &sat);
        fx32cd_mul(P, X, Y, 16, tbl, &sat);
        for (int i = 0; i < 16; i++) {
            int d = (int)(fx16_from_fx32(P[i], &sat) - p16[i]);
            if (d < 0) d = -d;
            if (d > worst) worst = d;
            if (d > 1) bad++;
        }
    }
    snprintf(msg, sizeof msg, "promoting fx16 -> fx32 and back is exact (%ld violations)", bad_conv);
    CHECK(bad_conv == 0, msg);
    snprintf(msg, sizeof msg, "an fx16 product equals the fx32 product rounded to fx16 within 1 unit (worst %d, %ld over)", worst, bad);
    CHECK(bad == 0, msg);
    {
        int sat2 = 0;
        CHECK(fx16_from_fx32(INT64_MAX, &sat2) == INT32_MAX && sat2 == 1 &&
              fx16_from_fx32(-INT64_MAX, &sat2) == -INT32_MAX && sat2 == 2, "fx32 -> fx16 conversion saturates");
    }
    snprintf(msg, sizeof msg, "storage: a 16-component fx16 element takes %d bytes, an fx32 one %d bytes (double: %d)",
             (int)(16 * sizeof(int32_t)), (int)(16 * sizeof(int64_t)), (int)(16 * sizeof(double)));
    CHECK(sizeof(int32_t) == 4 && sizeof(int64_t) == 8, msg);
}

int main(void)
{
    printf("Fixed point: Q16.16 (int32) and Q32.32 (int64)\n");
#ifdef __SIZEOF_INT128__
    printf("(reference: __int128 available)\n\n");
#else
    printf("(__int128 not available: exact-reference tests are skipped)\n\n");
#endif

#ifdef __SIZEOF_INT128__
    test_i128_primitives();
#endif

    printf("2) Q16.16 (fx16)\n");
#ifdef __SIZEOF_INT128__
    fx16_test_scalar();
#endif
    fx16_test_edges();
    fx16_test_cd();

    printf("3) Q32.32 (fx32)\n");
#ifdef __SIZEOF_INT128__
    fx32_test_scalar();
#endif
    fx32_test_edges();
    fx32_test_cd();

    test_cross_format();

    printf("\nResult: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
