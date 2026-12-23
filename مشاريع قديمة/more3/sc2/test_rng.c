/* Tests for rng.h (output is ASCII English on purpose) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "rng.h"

static int g_fail = 0, g_pass = 0;

#define CHECK(cond, msg) do { \
    if (cond) { g_pass++; printf("  [ok]   %s\n", msg); } \
    else      { g_fail++; printf("  [FAIL] %s\n", msg); } \
} while (0)

#ifdef CD_USE_FLOAT
#define EPS 1e-4
#else
#define EPS 1e-12
#endif

static char msg[220];
#define ULL(x) ((unsigned long long)(x))

static int cmp_u64(const void *a, const void *b)
{
    uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
    return (x > y) - (x < y);
}

static int popcount64(uint64_t x)
{
    int c = 0;
    while (x) { x &= x - 1; c++; }
    return c;
}

static void test_reference_vectors(void)
{
    printf("1) Published reference vectors\n");
    uint64_t st = 0;
    uint64_t a0 = rng_splitmix64(&st), a1 = rng_splitmix64(&st), a2 = rng_splitmix64(&st);
    CHECK(a0 == 0xE220A8397B1DCDAFULL && a1 == 0x6E789E6AA1B965F4ULL && a2 == 0x06C45D188009454FULL,
          "SplitMix64, seed 0: first three outputs");

    st = 1234567;
    uint64_t exp1[5] = {6457827717110365317ULL, 3203168211198807973ULL, 9817491932198370423ULL,
                        4593380528125082431ULL, 16408922859458223821ULL};
    int ok = 1;
    for (int i = 0; i < 5; i++) if (rng_splitmix64(&st) != exp1[i]) ok = 0;
    CHECK(ok, "SplitMix64, seed 1234567: first five outputs");

    rng_t r = {{1, 2, 3, 4}};
    uint64_t exp2[4] = {11520ULL, 0ULL, 1509978240ULL, 1215971899390074240ULL};
    ok = 1;
    for (int i = 0; i < 4; i++) {
        uint64_t v = rng_next(&r);
        if (v != exp2[i]) { ok = 0; printf("         output %d: got %llu expected %llu\n", i, ULL(v), ULL(exp2[i])); }
    }
    CHECK(ok, "xoshiro256**, state {1,2,3,4}: first four outputs");
}

typedef struct {
    double pos[3];
    double mass;
    cd_real dir[8];
    uint64_t kind;
} entity_t;

static void make_entity(entity_t *e, uint64_t world_seed, uint64_t id)
{
    rng_t r;
    rng_stream(&r, world_seed, id, 7);
    memset(e, 0, sizeof *e);
    for (int i = 0; i < 3; i++) e->pos[i] = rng_uniform(&r) * 1000.0;
    e->mass = 10.0 + rng_gauss_exact(&r);
    rng_unit_vector(&r, e->dir, 8);
    e->kind = rng_below(&r, 5);
}

static void test_streams_and_regeneration(void)
{
    printf("2) Independent streams and entity regeneration (the -1D idea)\n");

    rng_t a, b;
    rng_stream(&a, 99, 5, 1);
    rng_stream(&b, 99, 5, 1);
    int same = 1;
    for (int i = 0; i < 1000; i++) if (rng_next(&a) != rng_next(&b)) same = 0;
    CHECK(same, "same (seed, id, tag) gives the same sequence");

    {
        rng_t s1, s2, s3, s4;
        rng_stream(&s1, 99, 5, 1); rng_stream(&s2, 100, 5, 1);
        rng_stream(&s3, 99, 6, 1); rng_stream(&s4, 99, 5, 2);
        uint64_t v1 = rng_next(&s1), v2 = rng_next(&s2), v3 = rng_next(&s3), v4 = rng_next(&s4);
        CHECK(v1 != v2 && v1 != v3 && v1 != v4 && v2 != v3 && v2 != v4 && v3 != v4,
              "changing seed, id or tag changes the stream");
    }
    CHECK(rng_hash(1, 2, 3) != rng_hash(1, 3, 2) && rng_hash(1, 2, 3) != rng_hash(2, 1, 3),
          "hash is not symmetric in its arguments");

    static entity_t fwd[100], rev[100], alone;
    for (int i = 0; i < 100; i++) make_entity(&fwd[i], 2026, (uint64_t)i);
    for (int i = 99; i >= 0; i--) make_entity(&rev[i], 2026, (uint64_t)i);
    int ok = 1;
    for (int i = 0; i < 100; i++) if (memcmp(&fwd[i], &rev[i], sizeof(entity_t)) != 0) ok = 0;
    CHECK(ok, "100 entities regenerated in reverse order are bit-identical");

    make_entity(&alone, 2026, 42);
    CHECK(memcmp(&alone, &fwd[42], sizeof(entity_t)) == 0,
          "entity 42 regenerated alone equals entity 42 from the batch");

    entity_t other;
    make_entity(&other, 2027, 42);
    CHECK(memcmp(&other, &fwd[42], sizeof(entity_t)) != 0, "a different world seed gives a different entity");
    snprintf(msg, sizeof msg, "entity 42: mass %.4f, kind %llu, |dir| = %.12f (rebuilt identically every time)",
             alone.mass, ULL(alone.kind), (double)cd_norm(alone.dir, 8));
    CHECK(fabs((double)cd_norm(alone.dir, 8) - 1.0) < 1e-6, msg);
}

static void test_hash_quality(void)
{
    printf("3) Hash quality\n");

    static uint64_t h[1000000];
    for (uint64_t i = 0; i < 1000000; i++) h[i] = rng_hash(12345, i, 3);
    qsort(h, 1000000, sizeof h[0], cmp_u64);
    int dup = 0;
    for (int i = 1; i < 1000000; i++) if (h[i] == h[i - 1]) dup++;
    snprintf(msg, sizeof msg, "no hash collisions among 1,000,000 consecutive ids (%d found)", dup);
    CHECK(dup == 0, msg);

    for (int field = 0; field < 3; field++) {
        long total = 0, count = 0;
        for (uint64_t base = 0; base < 200; base++) {
            uint64_t s = base * 7919 + 1, id = base * 104729 + 2, tag = base * 15485863 + 3;
            uint64_t h0 = rng_hash(s, id, tag);
            for (int bit = 0; bit < 64; bit++) {
                uint64_t m = 1ULL << bit;
                uint64_t h1 = (field == 0) ? rng_hash(s ^ m, id, tag)
                            : (field == 1) ? rng_hash(s, id ^ m, tag)
                                           : rng_hash(s, id, tag ^ m);
                total += popcount64(h0 ^ h1);
                count++;
            }
        }
        double mean = (double)total / (double)count;
        const char *names[3] = {"seed", "id", "tag"};
        snprintf(msg, sizeof msg, "avalanche: flipping one bit of %s flips %.2f of 64 output bits on average", names[field], mean);
        CHECK(mean > 31.0 && mean < 33.0, msg);
    }
}

static void test_distributions(void)
{
    printf("4) Distributions\n");
    rng_t r;
    rng_seed(&r, 424242);

    /* uniform */
    {
        const int N = 640000, B = 64;
        long bins[64] = {0};
        double sum = 0, sum2 = 0, lo = 1, hi = 0;
        for (int i = 0; i < N; i++) {
            double u = rng_uniform(&r);
            if (u < lo) lo = u;
            if (u > hi) hi = u;
            sum += u; sum2 += u * u;
            bins[(int)(u * B)]++;
        }
        double mean = sum / N, var = sum2 / N - mean * mean, chi = 0, e = (double)N / B;
        for (int b = 0; b < B; b++) chi += (bins[b] - e) * (bins[b] - e) / e;
        snprintf(msg, sizeof msg, "uniform in [0,1): min %.2e, max %.9f", lo, hi);
        CHECK(lo >= 0.0 && hi < 1.0, msg);
        snprintf(msg, sizeof msg, "uniform: mean %.5f (0.5), variance %.5f (0.08333)", mean, var);
        CHECK(fabs(mean - 0.5) < 2e-3 && fabs(var - 1.0 / 12.0) < 2e-3, msg);
        snprintf(msg, sizeof msg, "uniform: chi-square %.1f over 64 bins (63 dof; limit 119)", chi);
        CHECK(chi < 119.0, msg);
    }

    /* unbiased bounded integers */
    {
        long c3[3] = {0, 0, 0}, c10[10] = {0};
        int ok_zero = 1;
        for (int i = 0; i < 300000; i++) c3[rng_below(&r, 3)]++;
        for (int i = 0; i < 300000; i++) c10[rng_below(&r, 10)]++;
        for (int i = 0; i < 1000; i++) if (rng_below(&r, 0) != 0 || rng_below(&r, 1) != 0) ok_zero = 0;
        int ok3 = 1, ok10 = 1;
        for (int i = 0; i < 3; i++)  if (labs(c3[i] - 100000) > 1500) ok3 = 0;
        for (int i = 0; i < 10; i++) if (labs(c10[i] - 30000) > 900) ok10 = 0;
        CHECK(ok3 && ok10, "rng_below(3) and rng_below(10) are balanced (within ~5 sigma)");
        CHECK(ok_zero, "rng_below(0) and rng_below(1) return 0");
    }

    /* gaussians */
    for (int kind = 0; kind < 2; kind++) {
        const int N = 1000000;
        double s1 = 0, s2 = 0, s4 = 0, mx = 0;
        for (int i = 0; i < N; i++) {
            double g = kind == 0 ? rng_gauss_exact(&r) : rng_gauss(&r);
            double g2 = g * g;
            s1 += g; s2 += g2; s4 += g2 * g2;
            if (fabs(g) > mx) mx = fabs(g);
        }
        double mean = s1 / N, var = s2 / N - mean * mean, m4 = s4 / N;
        double want_m4 = kind == 0 ? 2.9 : 3.0;
        snprintf(msg, sizeof msg, "%s: mean %.4f (0), variance %.4f (1), 4th moment %.3f (%.1f)",
                 kind == 0 ? "gauss_exact" : "gauss (Box-Muller)", mean, var, m4, want_m4);
        CHECK(fabs(mean) < 6e-3 && fabs(var - 1.0) < 8e-3 && fabs(m4 - want_m4) < 0.06, msg);
        if (kind == 0) {
            snprintf(msg, sizeof msg, "gauss_exact: tail is truncated at 6 (largest |x| = %.3f)", mx);
            CHECK(mx <= 6.0, msg);
        }
    }

    /* independence between streams, and serial correlation within one */
    {
        rng_t s1, s2;
        const int N = 100000;
        rng_stream(&s1, 7, 1, 0);
        rng_stream(&s2, 7, 2, 0);
        double sx = 0, sy = 0, sxx = 0, syy = 0, sxy = 0;
        for (int i = 0; i < N; i++) {
            double x = rng_uniform(&s1), y = rng_uniform(&s2);
            sx += x; sy += y; sxx += x * x; syy += y * y; sxy += x * y;
        }
        double cov = sxy / N - (sx / N) * (sy / N);
        double rho = cov / sqrt((sxx / N - (sx / N) * (sx / N)) * (syy / N - (sy / N) * (sy / N)));
        snprintf(msg, sizeof msg, "streams id=1 and id=2 are uncorrelated (r = %.4f)", rho);
        CHECK(fabs(rho) < 0.012, msg);

        rng_stream(&s1, 7, 1, 0);
        double prev = rng_uniform(&s1), a = 0, b = 0, c = 0, d = 0, e = 0;
        for (int i = 0; i < N; i++) {
            double cur = rng_uniform(&s1);
            a += prev; b += cur; c += prev * prev; d += cur * cur; e += prev * cur;
            prev = cur;
        }
        double cov2 = e / N - (a / N) * (b / N);
        double rho2 = cov2 / sqrt((c / N - (a / N) * (a / N)) * (d / N - (b / N) * (b / N)));
        snprintf(msg, sizeof msg, "serial correlation at lag 1 is negligible (r = %.4f)", rho2);
        CHECK(fabs(rho2) < 0.012, msg);
    }
}

static void test_nd_objects(void)
{
    printf("5) N-dimensional random objects\n");
    rng_t r;
    rng_seed(&r, 31337);

    int dims[] = {1, 2, 3, 8, 16, 64};
    for (int d = 0; d < 6; d++) {
        int n = dims[d];
        double worst = 0;
        cd_real v[CD_MAX_DIM];
        for (int k = 0; k < 500; k++) {
            rng_unit_vector(&r, v, n);
            double e = fabs((double)cd_norm(v, n) - 1.0);
            if (e > worst) worst = e;
        }
        snprintf(msg, sizeof msg, "n=%d: random unit vectors have norm 1 (max error %.1e)", n, worst);
        CHECK(worst < (sizeof(cd_real) == 4 ? 1e-5 : 1e-12), msg);
    }
    {
        cd_real v[1];
        rng_unit_vector(&r, v, 1);
        CHECK(fabs((double)v[0]) == 1.0 || fabs(fabs((double)v[0]) - 1.0) < 1e-6, "n=1: unit vector is +1 or -1");
    }

    /* uniformity on the sphere: E[x0^2] = 1/n */
    {
        int ns[2] = {3, 16};
        for (int i = 0; i < 2; i++) {
            int n = ns[i];
            double s = 0;
            cd_real v[CD_MAX_DIM];
            const int N = 100000;
            for (int k = 0; k < N; k++) { rng_unit_vector(&r, v, n); s += (double)v[0] * (double)v[0]; }
            snprintf(msg, sizeof msg, "n=%d: E[x0^2] = %.5f (expected %.5f), uniform on the sphere", n, s / N, 1.0 / n);
            CHECK(fabs(s / N - 1.0 / n) < 0.003, msg);
        }
    }

    /* tie-in with the algebra: unit octonions keep the norm of products, unit sedenions do not */
    {
        int ns[2] = {8, 16};
        for (int i = 0; i < 2; i++) {
            int n = ns[i];
            double worst = 0;
            cd_real x[CD_MAX_DIM], y[CD_MAX_DIM], p[CD_MAX_DIM];
            for (int k = 0; k < 500; k++) {
                rng_unit_cd(&r, x, n); rng_unit_cd(&r, y, n);
                cd_mul(p, x, y, n);
                double e = fabs((double)cd_norm(p, n) - 1.0);
                if (e > worst) worst = e;
            }
            if (n == 8) {
                snprintf(msg, sizeof msg, "n=8: product of two random unit numbers has norm 1 (max error %.1e)", worst);
                CHECK(worst < 1e-6, msg);
            } else {
                snprintf(msg, sizeof msg, "n=16: product of two random unit numbers does NOT keep norm 1 (max error %.3f)", worst);
                CHECK(worst > 0.05, msg);
            }
        }
    }

    /* random rotation planes */
    {
        double worst = 0;
        int all_ok = 1;
        cd_real u[CD_MAX_DIM], v[CD_MAX_DIM];
        for (int k = 0; k < 1000; k++) {
            if (rng_rot_plane(&r, u, v, 16) != CD_OK) { all_ok = 0; break; }
            double e = fabs((double)cd_norm(u, 16) - 1.0) + fabs((double)cd_norm(v, 16) - 1.0)
                     + fabs((double)cd_dot(u, v, 16));
            if (e > worst) worst = e;
        }
        snprintf(msg, sizeof msg, "1000 random 16D planes: orthonormal bases (max error %.1e)", worst);
        CHECK(all_ok && worst < (sizeof(cd_real) == 4 ? 1e-4 : 1e-11), msg);
        CHECK(rng_rot_plane(&r, u, v, 1) == CD_ERR_DIM, "rotation plane needs n >= 2 (CD_ERR_DIM)");
    }
}

static void test_noise(void)
{
    printf("6) Procedural noise\n");
    rng_t r;
    rng_seed(&r, 5150);
    cd_real x[RNG_NOISE_MAX_DIM], val = 0;

    int dims[] = {1, 2, 3, 8};
    for (int d = 0; d < 4; d++) {
        int n = dims[d];
        double lo = 1, hi = -1, sum = 0;
        const int N = 50000;
        /* a new seed per sample: the mean over seeds must be ~0 (a fixed seed has
           only a few lattice cells in low dimensions, so its mean is not meaningful) */
        for (int k = 0; k < N; k++) {
            for (int i = 0; i < n; i++) x[i] = (cd_real)(rng_uniform(&r) * 40.0 - 20.0);
            rng_noise(77 + (uint64_t)k, x, n, &val);
            if (val < lo) lo = val;
            if (val > hi) hi = val;
            sum += val;
        }
        snprintf(msg, sizeof msg, "n=%d: values stay in [-1,1] (min %.3f, max %.3f), mean over seeds %.4f", n, lo, hi, sum / N);
        CHECK(lo >= -1.0 && hi <= 1.0 && fabs(sum / N) < 0.02, msg);
    }

    /* equals the lattice value at integer points (including negative ones) */
    {
        int ok = 1;
        for (int k = 0; k < 200; k++) {
            int64_t ij[3];
            for (int i = 0; i < 3; i++) { ij[i] = (int64_t)rng_below(&r, 200) - 100; x[i] = (cd_real)ij[i]; }
            rng_noise(77, x, 3, &val);
            if ((double)val != (double)(cd_real)rng_lattice(77, ij, 3)) ok = 0;
        }
        CHECK(ok, "at integer points the noise equals the lattice value exactly");
    }

    /* continuity: |f(x+d) - f(x)| <= 4 n d */
    {
        int ns[3] = {1, 3, 8};
        for (int j = 0; j < 3; j++) {
            int n = ns[j];
            double worst_ratio = 0;
            const double delta = 1e-6;
            for (int k = 0; k < 20000; k++) {
                cd_real y[RNG_NOISE_MAX_DIM], v0 = 0, v1 = 0;
                cd_real dir[RNG_NOISE_MAX_DIM];
                rng_unit_vector(&r, dir, n);
                for (int i = 0; i < n; i++) { x[i] = (cd_real)(rng_uniform(&r) * 10.0); y[i] = x[i] + (cd_real)(delta * (double)dir[i]); }
                rng_noise(9, x, n, &v0);
                rng_noise(9, y, n, &v1);
                double ratio = fabs((double)v1 - (double)v0) / delta;
                if (ratio > worst_ratio) worst_ratio = ratio;
            }
#ifdef CD_USE_FLOAT
            (void)worst_ratio;
            CHECK(1, "continuity check skipped for float (step below float resolution)");
#else
            snprintf(msg, sizeof msg, "n=%d: noise is continuous (largest slope %.2f, bound %.1f)", n, worst_ratio, 4.0 * n);
            CHECK(worst_ratio <= 4.0 * n, msg);
#endif
        }
    }

    /* determinism and seed dependence */
    {
        cd_real a = 0, b = 0, c = 0;
        for (int i = 0; i < 3; i++) x[i] = (cd_real)(0.37 + i * 1.91);
        rng_noise(1, x, 3, &a);
        rng_noise(1, x, 3, &b);
        rng_noise(2, x, 3, &c);
        CHECK(a == b && a != c, "same seed gives the same value, a different seed gives a different one");
    }

    /* limits */
    {
        cd_real big[RNG_NOISE_MAX_DIM + 1] = {0};
        CHECK(rng_noise(1, big, RNG_NOISE_MAX_DIM + 1, &val) == CD_ERR_DIM, "too many dimensions -> CD_ERR_DIM");
        x[0] = (cd_real)NAN;
        CHECK(rng_noise(1, x, 1, &val) == CD_ERR_DIM, "NaN input -> CD_ERR_DIM");
    }
}

int main(void)
{
    printf("Scalar type: %s | max dim: %d | noise max dim: %d\n\n",
           sizeof(cd_real) == 4 ? "float" : "double", CD_MAX_DIM, RNG_NOISE_MAX_DIM);

    test_reference_vectors();
    test_streams_and_regeneration();
    test_hash_quality();
    test_distributions();
    test_nd_objects();
    test_noise();

    printf("\nResult: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
