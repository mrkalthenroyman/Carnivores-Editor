/* Tests for numsys.h (output is ASCII English on purpose) */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include "numsys.h"

static int g_fail = 0, g_pass = 0;

#define CHECK(cond, msg) do { \
    if (cond) { g_pass++; printf("  [ok]   %s\n", msg); } \
    else      { g_fail++; printf("  [FAIL] %s\n", msg); } \
} while (0)

#ifdef CD_USE_FLOAT
#define EPS     1e-4
#define TOL_D   1e-4
#define TOL_INV 1e-4
#else
#define EPS     1e-12
#define TOL_D   1e-12
#define TOL_INV 1e-9
#endif

static uint64_t g_rng = 0x5EEDBEEF12345ULL;
static double rnd(void)
{
    g_rng ^= g_rng << 13; g_rng ^= g_rng >> 7; g_rng ^= g_rng << 17;
    return (double)(g_rng >> 11) / 9007199254740992.0 * 2.0 - 1.0;
}
static void rv(cd_real *x, int n) { for (int i = 0; i < n; i++) x[i] = (cd_real)rnd(); }

static char msg[260];

static double md(const cd_real *a, const cd_real *b, int n)
{
    double m = 0;
    for (int i = 0; i < n; i++) { double d = fabs((double)a[i] - (double)b[i]); if (d > m) m = d; }
    return m;
}

/* ---------------------------------------------------------------- */

static int has_zero_divisor(int n, const signed char *mu)
{
    cd_real a[CD_MAX_DIM], b[CD_MAX_DIM], p[CD_MAX_DIM];
    for (int i = 0; i < n; i++) for (int j = i; j < n; j++) for (int s1 = -1; s1 <= 1; s1 += 2)
    for (int k = 0; k < n; k++) for (int l = k; l < n; l++) for (int s2 = -1; s2 <= 1; s2 += 2) {
        cd_zero(a, n); a[i] = 1; if (j != i) a[j] = (cd_real)s1;
        cd_zero(b, n); b[k] = 1; if (l != k) b[l] = (cd_real)s2;
        cdg_mul(p, a, b, n, mu);
        if (cd_norm2(p, n) < 1e-24) return 1;
    }
    return 0;
}

static double comm_err(int n, const signed char *mu)
{
    double w = 0;
    for (int k = 0; k < 100; k++) {
        cd_real x[CD_MAX_DIM], y[CD_MAX_DIM], p[CD_MAX_DIM], q[CD_MAX_DIM];
        rv(x, n); rv(y, n);
        cdg_mul(p, x, y, n, mu); cdg_mul(q, y, x, n, mu);
        if (md(p, q, n) > w) w = md(p, q, n);
    }
    return w;
}
static double assoc_err(int n, const signed char *mu)
{
    double w = 0;
    for (int k = 0; k < 100; k++) {
        cd_real x[CD_MAX_DIM], y[CD_MAX_DIM], z[CD_MAX_DIM], t[CD_MAX_DIM], l[CD_MAX_DIM], r[CD_MAX_DIM];
        rv(x, n); rv(y, n); rv(z, n);
        cdg_mul(t, x, y, n, mu); cdg_mul(l, t, z, n, mu);
        cdg_mul(t, y, z, n, mu); cdg_mul(r, x, t, n, mu);
        if (md(l, r, n) > w) w = md(l, r, n);
    }
    return w;
}
static double alt_err(int n, const signed char *mu)
{
    double w = 0;
    for (int k = 0; k < 100; k++) {
        cd_real x[CD_MAX_DIM], y[CD_MAX_DIM], t[CD_MAX_DIM], l[CD_MAX_DIM], r[CD_MAX_DIM];
        rv(x, n); rv(y, n);
        cdg_mul(t, x, x, n, mu); cdg_mul(l, t, y, n, mu);
        cdg_mul(t, x, y, n, mu); cdg_mul(r, x, t, n, mu);
        if (md(l, r, n) > w) w = md(l, r, n);
    }
    return w;
}
static double mult_err(int n, const signed char *mu)   /* q(xy) = q(x) q(y) */
{
    double w = 0;
    for (int k = 0; k < 100; k++) {
        cd_real x[CD_MAX_DIM], y[CD_MAX_DIM], p[CD_MAX_DIM];
        rv(x, n); rv(y, n);
        cdg_mul(p, x, y, n, mu);
        double e = fabs((double)cdg_quad(p, n, mu) - (double)cdg_quad(x, n, mu) * (double)cdg_quad(y, n, mu));
        if (e > w) w = e;
    }
    return w;
}

static void test_generalized_cd(void)
{
    printf("1) Generalized Cayley-Dickson with mu in {-1, 0, +1} per level (R2.2, R2.3)\n");
    signed char mu[CDG_MAX_LEVELS];

    /* mu = -1 must reproduce cd_mul exactly */
    {
        long bad = 0;
        for (int n = 1; n <= CD_MAX_DIM; n *= 2)
            for (int k = 0; k < 300; k++) {
                cd_real x[CD_MAX_DIM], y[CD_MAX_DIM], p[CD_MAX_DIM], q[CD_MAX_DIM];
                cdg_fill(mu, -1);
                rv(x, n); rv(y, n);
                cdg_mul(p, x, y, n, mu); cd_mul(q, x, y, n);
                for (int i = 0; i < n; i++) if (p[i] != q[i]) bad++;
            }
        snprintf(msg, sizeof msg, "mu = -1 at every level equals cd_mul bit for bit, n = 1..%d (%ld differing components)", CD_MAX_DIM, bad);
        CHECK(bad == 0, msg);
    }

    /* n = 2: j*j = mu, (1+j)(1-j) = 1 - j*j = 1 - mu, dual-number product formula */
    {
        int ok_sq = 1, ok_zd = 1;
        for (int m = -1; m <= 1; m++) {
            cd_real e1[2] = {0, 1}, a[2] = {1, 1}, b[2] = {1, -1}, p[2];
            mu[0] = (signed char)m;
            cdg_mul(p, e1, e1, 2, mu);
            if (p[0] != (cd_real)m || p[1] != 0) ok_sq = 0;
            cdg_mul(p, a, b, 2, mu);
            if (p[0] != (cd_real)(1 - m) || p[1] != 0) ok_zd = 0;
        }
        CHECK(ok_sq, "n=2: j*j = mu  (complex -1, dual 0, split +1)");
        CHECK(ok_zd, "n=2: (1+j)(1-j) = 1 - mu: 2 for complex, 1 for dual, exactly 0 for split numbers");

        mu[0] = 0;
        double w = 0;
        for (int k = 0; k < 200; k++) {
            cd_real x[2], y[2], p[2], e[2];
            rv(x, 2); rv(y, 2);
            cdg_mul(p, x, y, 2, mu);
            e[0] = x[0] * y[0]; e[1] = x[0] * y[1] + x[1] * y[0];
            if (md(p, e, 2) > w) w = md(p, e, 2);
        }
        snprintf(msg, sizeof msg, "mu = 0, n=2: (a+b e)(c+d e) = ac + (ad+bc) e (error %.1e), e*e = 0", w);
        CHECK(w < EPS, msg);
    }

    /* x * conj(x) is real and equals the quadratic form, for EVERY mu combination */
    {
        int dims[3] = {4, 8, 16};
        for (int d = 0; d < 3; d++) {
            int n = dims[d], L = cdg_levels(n), combos = 1;
            for (int i = 0; i < L; i++) combos *= 3;
            double worst_q = 0, worst_im = 0;
            for (int c = 0; c < combos; c++) {
                int t = c;
                for (int i = 0; i < L; i++) { mu[i] = (signed char)(t % 3 - 1); t /= 3; }
                for (int k = 0; k < 20; k++) {
                    cd_real x[CD_MAX_DIM], xs[CD_MAX_DIM], p[CD_MAX_DIM] = {0};
                    rv(x, n);
                    cd_conj(xs, x, n);
                    cdg_mul(p, x, xs, n, mu);
                    double e = fabs((double)p[0] - (double)cdg_quad(x, n, mu));
                    if (e > worst_q) worst_q = e;
                    for (int i = 1; i < n; i++) if (fabs((double)p[i]) > worst_im) worst_im = fabs((double)p[i]);
                }
            }
            snprintf(msg, sizeof msg, "n=%d: x*conj(x) is real and equals q(x) for all %d mu combinations (errors %.1e, %.1e)",
                     n, combos, worst_q, worst_im);
            CHECK(worst_q < EPS && worst_im < EPS, msg);
        }
    }

    /* measured properties, cross-checked against the standard literature */
    cdg_fill(mu, -1);
    {
        int n = 8;
        CHECK(!has_zero_divisor(n, mu) && assoc_err(n, mu) > 0.01 && alt_err(n, mu) < EPS,
              "n=8, mu=(-1,-1,-1) octonions: no zero divisors, non-associative, alternative");
    }
    {
        signed char sq[CDG_MAX_LEVELS] = {-1, 1};
        snprintf(msg, sizeof msg, "n=4, mu=(-1,+1) split-quaternions: associative (%.0e), non-commutative (%.2f), zero divisors, q multiplicative",
                 assoc_err(4, sq), comm_err(4, sq));
        CHECK(assoc_err(4, sq) < EPS && comm_err(4, sq) > 0.01 && has_zero_divisor(4, sq) && mult_err(4, sq) < EPS, msg);
    }
    {
        signed char so[CDG_MAX_LEVELS] = {-1, -1, 1};
        snprintf(msg, sizeof msg, "n=8, mu=(-1,-1,+1) split-octonions: non-associative (%.2f), alternative (%.0e), zero divisors, q multiplicative",
                 assoc_err(8, so), alt_err(8, so));
        CHECK(assoc_err(8, so) > 0.01 && alt_err(8, so) < EPS && has_zero_divisor(8, so) && mult_err(8, so) < EPS, msg);
    }
    {
        signed char ss[CDG_MAX_LEVELS] = {-1, -1, -1, 1};
        signed char se[CDG_MAX_LEVELS] = {-1, -1, -1, -1};
        snprintf(msg, sizeof msg, "n=16: neither the standard (%.2f) nor the split doubling (%.2f) is alternative",
                 alt_err(16, se), alt_err(16, ss));
        CHECK(alt_err(16, se) > 0.01 && alt_err(16, ss) > 0.01, msg);
    }

    /* inverse and null elements */
    {
        double worst = 0;
        signed char so[CDG_MAX_LEVELS] = {-1, -1, 1};
        signed char sq[CDG_MAX_LEVELS] = {-1, 1};
        signed char *tests[2] = {sq, so};
        int dims[2] = {4, 8};
        for (int t = 0; t < 2; t++) {
            int n = dims[t];
            for (int k = 0; k < 200; k++) {
                cd_real x[CD_MAX_DIM], xi[CD_MAX_DIM], p[CD_MAX_DIM], one[CD_MAX_DIM];
                cd_one(one, n);
                rv(x, n);
                if (fabs((double)cdg_quad(x, n, tests[t])) < 0.05) continue;     /* skip near-null samples */
                if (cdg_inv(xi, x, n, tests[t], CD_DIV_ERROR) != CD_OK) continue;
                cdg_mul(p, x, xi, n, tests[t]);
                double e = md(p, one, n);
                cdg_mul(p, xi, x, n, tests[t]);
                if (md(p, one, n) > e) e = md(p, one, n);
                if (e > worst) worst = e;
            }
        }
        snprintf(msg, sizeof msg, "split-quaternions and split-octonions: x * x^-1 = x^-1 * x = 1 (max error %.1e)", worst);
        CHECK(worst < TOL_INV, msg);

        signed char s2[CDG_MAX_LEVELS] = {1};
        cd_real nullx[2] = {1, 1}, nullz[2] = {1, -1}, p[2], out[2];
        cdg_mul(p, nullx, nullz, 2, s2);
        CHECK(p[0] == 0 && p[1] == 0, "split n=2: (1,1)*(1,-1) = 0, two nonzero numbers with product zero");
        CHECK(cdg_inv(out, nullx, 2, s2, CD_DIV_ERROR) == CD_ERR_DIV_ZERO,
              "the null element (1,1) is not invertible (q = 0): CD_ERR_DIV_ZERO");
    }

    /* argument checks and aliasing */
    {
        cd_real x[4] = {1, 2, 3, 4}, y[4] = {4, 3, 2, 1}, ref[4];
        signed char bad[CDG_MAX_LEVELS] = {-1, 2};
        cdg_fill(mu, -1);
        CHECK(cdg_mul(ref, x, y, 4, bad) == CD_ERR_INDEX, "mu outside {-1,0,+1} -> CD_ERR_INDEX");
        CHECK(cdg_mul(ref, x, y, 3, mu) == CD_ERR_DIM, "n = 3 -> CD_ERR_DIM");
        cdg_mul(ref, x, y, 4, mu);
        cdg_mul(x, x, y, 4, mu);
        CHECK(md(x, ref, 4) == 0, "output may alias an input");
    }
}

/* ---------------------------------------------------------------- */

static double relerr(double got, double want) { return fabs(got - want) / (1.0 + fabs(want)); }

static void test_dual_numbers(void)
{
    printf("2) Dual numbers: exact forward-mode differentiation (R2.4)\n");

    double xs[3] = {0.3, 1.1, 2.7};
    const char *names[4] = {"x^3 sin(x) / (1 + x^2)", "exp(-x^2) sqrt(x)", "log(x) cos(x) + x^2.5", "sin(cos(sin(x)))"};
    double worst[4] = {0, 0, 0, 0};
    double fd_err_f4 = 0;
    for (int k = 0; k < 3; k++) {
        double x = xs[k];
        dual X = dual_var((cd_real)x), r;
        double d, e;

        /* f1 = x^3 sin(x) / (1 + x^2) */
        r = dual_div(dual_mul(dual_pow(X, 3), dual_sin(X)), dual_add(dual_const(1), dual_mul(X, X)));
        d = ((3 * x * x * sin(x) + x * x * x * cos(x)) * (1 + x * x) - x * x * x * sin(x) * 2 * x) / ((1 + x * x) * (1 + x * x));
        e = relerr((double)r.du, d); if (e > worst[0]) worst[0] = e;
        e = relerr((double)r.re, x * x * x * sin(x) / (1 + x * x)); if (e > worst[0]) worst[0] = e;

        /* f2 = exp(-x^2) sqrt(x) */
        r = dual_mul(dual_exp(dual_neg(dual_mul(X, X))), dual_sqrt(X));
        d = exp(-x * x) * (-2 * x * sqrt(x) + 0.5 / sqrt(x));
        e = relerr((double)r.du, d); if (e > worst[1]) worst[1] = e;

        /* f3 = log(x) cos(x) + x^2.5 */
        r = dual_add(dual_mul(dual_log(X), dual_cos(X)), dual_pow(X, (cd_real)2.5));
        d = cos(x) / x - log(x) * sin(x) + 2.5 * pow(x, 1.5);
        e = relerr((double)r.du, d); if (e > worst[2]) worst[2] = e;

        /* f4 = sin(cos(sin(x)))  (chain rule through three functions) */
        r = dual_sin(dual_cos(dual_sin(X)));
        d = cos(cos(sin(x))) * (-sin(sin(x))) * cos(x);
        e = relerr((double)r.du, d); if (e > worst[3]) worst[3] = e;
        {   /* compare with a central finite difference of the same function */
            double h = 1e-5;
            double fd = (sin(cos(sin(x + h))) - sin(cos(sin(x - h)))) / (2 * h);
            double ef = relerr(fd, d); if (ef > fd_err_f4) fd_err_f4 = ef;
        }
    }
    for (int f = 0; f < 4; f++) {
        snprintf(msg, sizeof msg, "d/dx [%s] at 3 points: relative error %.1e", names[f], worst[f]);
        CHECK(worst[f] < TOL_D, msg);
    }
#ifndef CD_USE_FLOAT
    snprintf(msg, sizeof msg, "automatic differentiation is exact: error %.1e vs %.1e for a central finite difference", worst[3], fd_err_f4);
    CHECK(worst[3] < 1e-14 && fd_err_f4 > 10 * worst[3], msg);
#endif

    {
        dual X = dual_var(3), r = dual_pow(X, 0);
        CHECK(r.re == 1 && r.du == 0, "x^0 = 1 with derivative 0 (also at a nonzero point)");
        r = dual_pow(X, 2);
        CHECK(fabs((double)r.re - 9) < EPS && fabs((double)r.du - 6) < EPS, "x^2 at x=3: value 9, derivative 6");
        dual Z = dual_var(0);
        CHECK(isinf((double)dual_sqrt(Z).du), "sqrt at 0 has an infinite derivative (IEEE semantics, documented)");
        dual c = dual_const(5);
        CHECK(dual_mul(c, X).du == 5 && dual_sub(X, X).du == 0, "constants carry no derivative, x - x has derivative 0");
    }
}

/* f(x) = x0 x1 sin(x2) + exp(x3 x0) + sqrt(x1^2 + x2^2 + 1) */
static dual f4vars(const dual *x, int n, void *ctx)
{
    (void)n; (void)ctx;
    dual a = dual_mul(dual_mul(x[0], x[1]), dual_sin(x[2]));
    dual b = dual_exp(dual_mul(x[3], x[0]));
    dual c = dual_sqrt(dual_add(dual_add(dual_mul(x[1], x[1]), dual_mul(x[2], x[2])), dual_const(1)));
    return dual_add(dual_add(a, b), c);
}
/* f(x) = sum_i sin(x_i) x_{i+1}  (cyclic) */
static dual fcyc(const dual *x, int n, void *ctx)
{
    (void)ctx;
    dual s = dual_const(0);
    for (int i = 0; i < n; i++) s = dual_add(s, dual_mul(dual_sin(x[i]), x[(i + 1) % n]));
    return s;
}

static void test_gradient(void)
{
    printf("3) Multi-variable gradient and directional derivative (R2.5)\n");
    {
        cd_real x[4] = {0.7, -1.3, 0.9, 0.4}, g[4], val;
        cd_status st = ad_gradient(f4vars, x, 4, g, &val, NULL);
        double x0 = x[0], x1 = x[1], x2 = x[2], x3 = x[3];
        double s = sqrt(x1 * x1 + x2 * x2 + 1);
        double want[4] = {
            x1 * sin(x2) + x3 * exp(x3 * x0),
            x0 * sin(x2) + x1 / s,
            x0 * x1 * cos(x2) + x2 / s,
            x0 * exp(x3 * x0)
        };
        double w = 0;
        for (int i = 0; i < 4; i++) { double e = relerr((double)g[i], want[i]); if (e > w) w = e; }
        double wantv = x0 * x1 * sin(x2) + exp(x3 * x0) + s;
        snprintf(msg, sizeof msg, "4-variable gradient matches the analytic one (relative error %.1e), value error %.1e",
                 w, fabs((double)val - wantv));
        CHECK(st == CD_OK && w < TOL_D && fabs((double)val - wantv) < EPS, msg);
    }
    {
        int n = 16;
        cd_real x[16], g[16];
        for (int i = 0; i < n; i++) x[i] = (cd_real)(0.3 + 0.17 * i);
        cd_status st = ad_gradient(fcyc, x, n, g, NULL, NULL);
        double w = 0;
        for (int i = 0; i < n; i++) {
            double want = cos((double)x[i]) * (double)x[(i + 1) % n] + sin((double)x[(i + n - 1) % n]);
            double e = relerr((double)g[i], want);
            if (e > w) w = e;
        }
        snprintf(msg, sizeof msg, "16-variable cyclic function: gradient error %.1e", w);
        CHECK(st == CD_OK && w < TOL_D, msg);

        cd_real d[16], val, deriv;
        for (int i = 0; i < n; i++) d[i] = (cd_real)rnd();
        ad_directional(fcyc, x, d, n, &val, &deriv, NULL);
        double dot = 0;
        for (int i = 0; i < n; i++) dot += (double)g[i] * (double)d[i];
        snprintf(msg, sizeof msg, "directional derivative = gradient . direction (%.6f vs %.6f)", (double)deriv, dot);
        CHECK(fabs((double)deriv - dot) < 1e3 * EPS, msg);
    }
    {
        cd_real x[1] = {0}, g[1];
        CHECK(ad_gradient(fcyc, x, 0, g, NULL, NULL) == CD_ERR_DIM &&
              ad_gradient(fcyc, x, AD_MAX_VARS + 1, g, NULL, NULL) == CD_ERR_DIM, "variable count out of range -> CD_ERR_DIM");
    }
}

/* ---------------------------------------------------------------- */

typedef struct { const char *name; int op; double a; int a_inf; double b; int b_inf; int expect; double value; } pr_case;
/* expect: 0 finite value, 1 infinity, 2 indeterminate */

static pr_case PR_CASES[] = {
    {"5 + inf",     0, 5, 0, 0, 1, 1, 0}, {"inf + 5", 0, 0, 1, 5, 0, 1, 0}, {"0 + inf", 0, 0, 0, 0, 1, 1, 0},
    {"inf + inf",   0, 0, 1, 0, 1, 2, 0},
    {"inf - inf",   1, 0, 1, 0, 1, 2, 0}, {"inf - 5", 1, 0, 1, 5, 0, 1, 0}, {"5 - inf", 1, 5, 0, 0, 1, 1, 0},
    {"0 * inf",     2, 0, 0, 0, 1, 2, 0}, {"inf * 0", 2, 0, 1, 0, 0, 2, 0}, {"inf * inf", 2, 0, 1, 0, 1, 1, 0},
    {"5 * inf",     2, 5, 0, 0, 1, 1, 0}, {"-3 * inf", 2, -3, 0, 0, 1, 1, 0},
    {"1 / 0",       3, 1, 0, 0, 0, 1, 0}, {"-1 / 0", 3, -1, 0, 0, 0, 1, 0}, {"0 / 0", 3, 0, 0, 0, 0, 2, 0},
    {"inf / inf",   3, 0, 1, 0, 1, 2, 0}, {"1 / inf", 3, 1, 0, 0, 1, 0, 0}, {"inf / 5", 3, 0, 1, 5, 0, 1, 0},
    {"5 / inf",     3, 5, 0, 0, 1, 0, 0}, {"inf / 0", 3, 0, 1, 0, 0, 1, 0}, {"0 / inf", 3, 0, 0, 0, 1, 0, 0},
    {"6 / 3",       3, 6, 0, 3, 0, 0, 2}, {"2 + 3", 0, 2, 0, 3, 0, 0, 5}, {"2 * -4", 2, 2, 0, -4, 0, 0, -8},
};

static void test_projective(void)
{
    printf("4) Projective real line [num:den] (R2.6)\n");

    int ok = 1, n_cases = (int)(sizeof PR_CASES / sizeof PR_CASES[0]);
    for (int i = 0; i < n_cases; i++) {
        pr_case *c = &PR_CASES[i];
        pr a = {0, 1}, b = {0, 1}, r = {0, 1};
        if (c->a_inf) a = pr_inf(); else pr_from_real(&a, (cd_real)c->a);
        if (c->b_inf) b = pr_inf(); else pr_from_real(&b, (cd_real)c->b);
        cd_status st = (c->op == 0) ? pr_add(&r, a, b) : (c->op == 1) ? pr_sub(&r, a, b)
                     : (c->op == 2) ? pr_mul(&r, a, b) : pr_div(&r, a, b);
        int good;
        if (c->expect == 2)      good = (st == CD_ERR_INDETERMINATE);
        else if (c->expect == 1) good = (st == CD_OK && pr_is_inf(r));
        else { cd_real v = 0; good = (st == CD_OK && pr_to_real(r, &v) && fabs((double)v - c->value) < EPS); }
        if (!good) { ok = 0; printf("         case failed: %s (status %s)\n", c->name, cd_status_name(st)); }
    }
    snprintf(msg, sizeof msg, "%d operation cases: inf + x = inf, 1/inf = 0, 1/0 = inf; inf+inf, inf-inf, 0*inf, 0/0, inf/inf are indeterminate", n_cases);
    CHECK(ok, msg);

    {
        /* on finite values the projective operations equal the real ones exactly */
        int same = 1;
        for (int k = 0; k < 2000; k++) {
            cd_real x = (cd_real)(rnd() * 100), y = (cd_real)(rnd() * 100);
            pr a = {0, 1}, b = {0, 1}, r = {0, 1};
            pr_from_real(&a, x); pr_from_real(&b, y);
            cd_real v = 0;
            pr_add(&r, a, b); pr_to_real(r, &v); if (v != x + y) same = 0;
            pr_sub(&r, a, b); pr_to_real(r, &v); if (v != x - y) same = 0;
            pr_mul(&r, a, b); pr_to_real(r, &v); if (v != x * y) same = 0;
            if (y != 0) { pr_div(&r, a, b); pr_to_real(r, &v); if (v != x / y) same = 0; }
        }
        CHECK(same, "on 2000 random finite pairs add, sub, mul and div equal the real operations exactly");
    }
    {
        pr inf = pr_inf(), ni = {0, 1}, five = {0, 1};
        pr_from_real(&five, 5);
        pr_neg(&ni, inf);
        pr z1 = {0, 1}, z2 = {0, 1};
        pr_from_real(&z1, (cd_real)0); pr_from_real(&z2, -(cd_real)0);
        CHECK(pr_eq(ni, inf) && pr_eq(z1, z2) && !pr_eq(inf, five), "-inf is inf (unsigned), 0 equals -0, inf differs from 5");
        pr fromp = {0, 1}, fromn = {0, 1}, fromnan = {0, 1};
        CHECK(pr_from_real(&fromp, (cd_real)INFINITY) == CD_OK && pr_from_real(&fromn, -(cd_real)INFINITY) == CD_OK &&
              pr_eq(fromp, fromn) && pr_from_real(&fromnan, (cd_real)NAN) == CD_ERR_NON_FINITE,
              "+inf and -inf convert to the same point; NaN -> CD_ERR_NON_FINITE");
    }
    {
        /* consistency with the scalar division policies */
        double nums[3] = {-2, 0, 3};
        int ok2 = 1;
        for (int i = 0; i < 3; i++) {
            pr a = {0, 1}, z = {0, 1}, r = {0, 1};
            pr_from_real(&a, (cd_real)nums[i]); pr_from_real(&z, 0);
            cd_status s1 = pr_div(&r, a, z), s2;
            cd_real v = cd_rdiv((cd_real)nums[i], 0, CD_DIV_PROJECTIVE, &s2);
            if (s1 != s2) ok2 = 0;
            if (s1 == CD_OK && !(pr_is_inf(r) && isinf((double)v))) ok2 = 0;
        }
        CHECK(ok2, "pr_div by 0 agrees with cd_rdiv(CD_DIV_PROJECTIVE) for -2, 0 and 3");
    }
    {
        double big = sizeof(cd_real) == 4 ? 1e30 : 1e200;
        pr a = {0, 1}, r = {0, 1};
        pr_from_real(&a, (cd_real)big);
        CHECK(pr_mul(&r, a, a) == CD_ERR_NON_FINITE, "a finite result that overflows is reported as CD_ERR_NON_FINITE, not silently infinity");
    }
}

/* ---------------------------------------------------------------- */

static void fill_cplx(cplx *a, int N) { for (int i = 0; i < N; i++) a[i] = cx_make((cd_real)rnd(), (cd_real)rnd()); }
static double cdist(cplx a, cplx b) { return sqrt((double)cx_abs2(cx_sub(a, b))); }

/* Kronecker product of two dense square complex matrices */
static void kron(cplx *out, const cplx *A, int na, const cplx *B, int nb)
{
    int N = na * nb;
    for (int i = 0; i < na; i++) for (int j = 0; j < na; j++)
        for (int k = 0; k < nb; k++) for (int l = 0; l < nb; l++)
            out[(i * nb + k) * N + (j * nb + l)] = cx_mul(A[i * na + j], B[k * nb + l]);
}

static void test_state_vectors(void)
{
    printf("5) Complex state vectors (R2.7)\n");
    enum { N = 8 };
    cplx a[N], b[N], c[N], d[N];
    fill_cplx(a, N); fill_cplx(b, N); fill_cplx(c, N); fill_cplx(d, N);

    {
        double w = cdist(qv_inner(a, b, N), cx_conj(qv_inner(b, a, N)));
        snprintf(msg, sizeof msg, "Hermitian symmetry <a|b> = conj(<b|a>) (error %.1e)", w);
        CHECK(w < EPS, msg);

        cplx lam = cx_make((cd_real)0.3, (cd_real)-1.7), lb[N], la[N];
        for (int i = 0; i < N; i++) { lb[i] = cx_mul(lam, b[i]); la[i] = cx_mul(lam, a[i]); }
        double e1 = cdist(qv_inner(a, lb, N), cx_mul(lam, qv_inner(a, b, N)));
        double e2 = cdist(qv_inner(la, b, N), cx_mul(cx_conj(lam), qv_inner(a, b, N)));
        snprintf(msg, sizeof msg, "linear in the second argument (%.1e), antilinear in the first (%.1e)", e1, e2);
        CHECK(e1 < EPS && e2 < EPS, msg);

        cplx self = qv_inner(a, a, N);
        CHECK(fabs((double)self.im) < EPS && self.re > 0 && fabs((double)self.re - (double)qv_norm2(a, N)) < EPS,
              "<a|a> is real, positive and equals the squared norm");
    }
    {
        cplx u[N];
        cd_status st = qv_normalize(u, a, N, CD_DIV_ERROR);
        CHECK(st == CD_OK && fabs((double)qv_norm2(u, N) - 1.0) < EPS, "qv_normalize gives a unit state");
        cplx z[N];
        for (int i = 0; i < N; i++) z[i] = cx_make(0, 0);
        CHECK(qv_normalize(u, z, N, CD_DIV_ERROR) == CD_ERR_DIV_ZERO &&
              qv_normalize(u, z, N, CD_DIV_PROJECTIVE) == CD_ERR_INDETERMINATE,
              "the zero state follows the division policy (ERROR -> CD_ERR_DIV_ZERO, PROJECTIVE -> CD_ERR_INDETERMINATE)");
    }
    {
        cplx na_[4], nb_[8], t1[32], t2[32];
        fill_cplx(na_, 4); fill_cplx(nb_, 8);
        qv_normalize(na_, na_, 4, CD_DIV_ERROR);
        qv_normalize(nb_, nb_, 8, CD_DIV_ERROR);
        cd_status st = qv_tensor(t1, na_, 4, nb_, 8);
        CHECK(st == CD_OK && fabs((double)qv_norm2(t1, 32) - 1.0) < EPS, "the tensor product of two normalized states is normalized (4 x 8 = 32 amplitudes)");

        cplx ca[4], cb[8];
        fill_cplx(ca, 4); fill_cplx(cb, 8);
        qv_tensor(t2, ca, 4, cb, 8);
        cplx lhs = qv_inner(t1, t2, 32), rhs = cx_mul(qv_inner(na_, ca, 4), qv_inner(nb_, cb, 8));
        snprintf(msg, sizeof msg, "<a(x)b | c(x)d> = <a|c> <b|d> (error %.1e)", cdist(lhs, rhs));
        CHECK(cdist(lhs, rhs) < EPS, msg);

        cplx big[QV_MAX_DIM];
        CHECK(qv_tensor(big, a, N, a, N) == CD_OK && qv_tensor(big, big, 32, big, 32) == CD_OK &&
              qv_tensor(big, big, 64, big, 32) == CD_ERR_DIM,
              "a product of exactly QV_MAX_DIM amplitudes is accepted, a larger one -> CD_ERR_DIM");
    }
    {
        /* U = H (x) S (x) H : an 8 x 8 unitary built from gates */
        cplx H[4], S[4], HS[16], U[64];
        cd_real r = (cd_real)(1.0 / sqrt(2.0));
        H[0] = cx_make(r, 0); H[1] = cx_make(r, 0); H[2] = cx_make(r, 0); H[3] = cx_make(-r, 0);
        S[0] = cx_make(1, 0); S[1] = cx_make(0, 0); S[2] = cx_make(0, 0); S[3] = cx_make(0, 1);
        kron(HS, H, 2, S, 2);
        kron(U, HS, 4, H, 2);
        double ue = qv_unitary_error(U, N);
        snprintf(msg, sizeof msg, "H (x) S (x) H is unitary (error %.1e)", ue);
        CHECK(ue < EPS, msg);

        cplx x[N], y[N], ref[N];
        fill_cplx(x, N);
        qv_normalize(x, x, N, CD_DIV_ERROR);
        qv_apply(y, U, x, N);
        CHECK(fabs((double)qv_norm2(y, N) - 1.0) < EPS, "a unitary operator preserves the norm of a state");

        qv_apply(ref, U, x, N);
        qv_apply(x, U, x, N);
        double w = 0;
        for (int i = 0; i < N; i++) { double e = cdist(x[i], ref[i]); if (e > w) w = e; }
        CHECK(w == 0, "qv_apply works when the output aliases the input");

        cplx M[4] = {cx_make(1, 0), cx_make(1, 0), cx_make(0, 0), cx_make(1, 0)};
        double me = qv_unitary_error(M, 2);
        snprintf(msg, sizeof msg, "a non-unitary matrix is detected (error %.2f)", me);
        CHECK(me > 0.1, msg);
    }
}

int main(void)
{
    printf("Scalar type: %s | max dim: %d | max vars: %d | max amplitudes: %d\n\n",
           sizeof(cd_real) == 4 ? "float" : "double", CD_MAX_DIM, AD_MAX_VARS, QV_MAX_DIM);

    test_generalized_cd();
    test_dual_numbers();
    test_gradient();
    test_projective();
    test_state_vectors();

    printf("\nResult: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
