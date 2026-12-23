/* Tests for law.h (output is ASCII English on purpose) */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include "law.h"

static int g_fail = 0, g_pass = 0;

#define CHECK(cond, msg) do { \
    if (cond) { g_pass++; printf("  [ok]   %s\n", msg); } \
    else      { g_fail++; printf("  [FAIL] %s\n", msg); } \
} while (0)

#ifdef CD_USE_FLOAT
#define EPS 1e-2
#else
#define EPS 1e-6
#endif

#define PI 3.14159265358979323846

/* tolerances written for double: float needs looser ones (and its finite-difference
   reference is meaningless, so the derivative test only checks sanity there) */
#ifdef CD_USE_FLOAT
#define TOL_EXT 1e-3
#define TOL_AD  1.0
#else
#define TOL_EXT 1e-6
#define TOL_AD  1e-7
#endif

static uint64_t g_rng = 0xA0761D6478BD642FULL;
static double rnd(void)
{
    g_rng ^= g_rng << 13; g_rng ^= g_rng >> 7; g_rng ^= g_rng << 17;
    return (double)(g_rng >> 11) / 9007199254740992.0 * 2.0 - 1.0;
}
static void rand_vec(cd_real *x, int n)
{
    for (int i = 0; i < n; i++) x[i] = (cd_real)rnd();
}

static law_tree T, T2;
static law_params P;
static char msg[200];

static void state_set(law_state *s, int n, const cd_real *x, const cd_real *v)
{
    memset(s, 0, sizeof *s);
    cd_copy(s->x, x, n);
    cd_copy(s->v, v, n);
}

static cd_status run(const law_tree *tr, const law_params *p, int n,
                     law_state *s, cd_real dt, int steps, const law_config *cfg)
{
    for (int i = 0; i < steps; i++) {
        cd_status st = law_advance(tr, p, n, s, dt, cfg);
        if (st != CD_OK) return st;
    }
    return CD_OK;
}

static double vdiff(const cd_real *a, const cd_real *b, int n)
{
    double m = 0;
    for (int i = 0; i < n; i++) {
        double d = fabs((double)a[i] - (double)b[i]);
        if (d > m) m = d;
    }
    return m;
}

static void test_tree_structure(void)
{
    printf("1) Tree structure and validation\n");
    cd_real out[2];

    law_init(&T);
    int last = 0;
    for (int i = 0; i < LAW_MAX_NODES; i++) last = law_const(&T, 1);
    CHECK(last == LAW_MAX_NODES - 1 && law_const(&T, 1) == -1, "tree capacity is enforced");

    law_init(&T);
    law_const(&T, 1);
    CHECK(law_add(&T, 0, 99) == -1 && law_neg(&T, -1) == -1, "invalid child indices are rejected");
    CHECK(law_param(&T, LAW_MAX_PARAMS) == -1, "parameter index out of range is rejected");
    CHECK(law_set_root(&T, 5) == CD_ERR_BAD_TREE, "invalid root is rejected");

    law_recipe_constant(&T);
    law_params_clear(&P);
    CHECK(law_eval(&T, &P, 2, out, out, 0, out) == CD_ERR_UNSET_PARAM, "unset parameter -> CD_ERR_UNSET_PARAM");
    cd_real g[2] = {0, -9.8};
    law_params_set(&P, 0, g, 2);
    CHECK(law_eval(&T, &P, 3, out, out, 0, out) == CD_ERR_DIM, "dimension 3 (not a power of two) -> CD_ERR_DIM");

    law_recipe_rotational(&T);
    T.node[1].a = 7;
    T.node[2].a = 5;
    CHECK(law_eval(&T, &P, 2, out, out, 0, out) == CD_ERR_BAD_TREE, "corrupted tree is detected, not executed");
}

static void test_flexible_gravity(void)
{
    printf("2) Flexible gravity: the same engine, different laws\n");
    cd_real g[2] = {0, -9.8}, x0[2] = {0, 100}, v0[2] = {3, 0};
    law_state s;
    law_config free_cfg = law_config_free(0);

    law_recipe_constant(&T);
    law_params_clear(&P);
    law_params_set(&P, 0, g, 2);
    state_set(&s, 2, x0, v0);
    run(&T, &P, 2, &s, (cd_real)0.01, 200, &free_cfg);
    snprintf(msg, sizeof msg, "g = 9.8: after 2 s position (%.4f, %.4f), expected (6, 80.4)", (double)s.x[0], (double)s.x[1]);
    CHECK(fabs(s.x[0] - 6) < EPS && fabs(s.x[1] - 80.4) < EPS, msg);

    law_recipe_scaled(&T);
    double scales[3] = {0.0, -1.0, 0.5};
    double expect_y[3] = {100.0, 119.6, 90.2};
    const char *names[3] = {"g = 0 (no gravity)", "g = -9.8 (objects rise)", "g = 4.9 (half gravity)"};
    for (int k = 0; k < 3; k++) {
        law_params_clear(&P);
        law_params_set(&P, 0, g, 2);
        law_params_set_real(&P, 1, (cd_real)scales[k], 2);
        state_set(&s, 2, x0, v0);
        run(&T, &P, 2, &s, (cd_real)0.01, 200, &free_cfg);
        snprintf(msg, sizeof msg, "%s: y = %.4f (expected %.1f)", names[k], (double)s.x[1], expect_y[k]);
        CHECK(fabs(s.x[1] - expect_y[k]) < EPS, msg);
    }
}

static void test_rotational(void)
{
    printf("3) Rotational law a = g (x) v with g = i\n");
    law_config cfg = law_config_free(0);
    law_state s;
    cd_real zero2[2] = {0, 0}, v0[2] = {1, 0};
    cd_real gi[2] = {0, 1};

    law_recipe_rotational(&T);
    law_params_clear(&P);
    law_params_set(&P, 0, gi, 2);
    state_set(&s, 2, zero2, v0);
    double worst_speed = 0;
    int steps = 1000;
    cd_real dt = (cd_real)(2 * PI / steps);
    for (int k = 0; k < steps; k++) {
        law_advance(&T, &P, 2, &s, dt, &cfg);
        double e = fabs((double)cd_norm(s.v, 2) - 1.0);
        if (e > worst_speed) worst_speed = e;
    }
    snprintf(msg, sizeof msg, "g = i: one full period returns to the start (position error %.1e)", fabs((double)s.x[0]) + fabs((double)s.x[1]));
    CHECK(fabs(s.x[0]) < EPS && fabs(s.x[1]) < EPS, msg);
    snprintf(msg, sizeof msg, "g = i: speed stays constant (max deviation %.1e)", worst_speed);
    CHECK(worst_speed < EPS, msg);

    cd_real g2i[2] = {0, 2};
    law_params_set(&P, 0, g2i, 2);
    state_set(&s, 2, zero2, v0);
    steps = 500; dt = (cd_real)((PI / 2) / steps);
    run(&T, &P, 2, &s, dt, steps, &cfg);
    snprintf(msg, sizeof msg, "g = 2i: half period reaches (0, 1): got (%.4f, %.4f)", (double)s.x[0], (double)s.x[1]);
    CHECK(fabs(s.x[0]) < EPS && fabs(s.x[1] - 1.0) < EPS, msg);
}

static void unit_imaginary(cd_real *g, int n)
{
    rand_vec(g, n);
    g[0] = 0;
    cd_scale(g, g, (cd_real)1 / cd_norm(g, n), n);
}

static void integrate_rotational(int n, const cd_real *g, const cd_real *v0,
                                 cd_real T_param, int steps, double *speed_dev,
                                 double *return_dev)
{
    law_config cfg = law_config_free(0);
    law_state s;
    cd_real x0[CD_MAX_DIM] = {0};
    law_recipe_rotational(&T2);
    law_params_clear(&P);
    law_params_set(&P, 0, g, n);
    state_set(&s, n, x0, v0);
    double sp0 = (double)cd_norm(v0, n), worst = 0;
    for (int k = 0; k < steps; k++) {
        if (law_advance(&T2, &P, n, &s, T_param / steps, &cfg) != CD_OK) { worst = 1e9; break; }
        double e = fabs((double)cd_norm(s.v, n) - sp0);
        if (e > worst) worst = e;
    }
    *speed_dev = worst;
    *return_dev = vdiff(s.v, v0, n);
}

static void test_dimension_dependence(void)
{
    printf("4) The same law behaves differently by dimension (pure imaginary g)\n");

    double worst_id = 0;
    for (int n = 2; n <= 64; n *= 2) {
        for (int trial = 0; trial < 20; trial++) {
            cd_real g[CD_MAX_DIM], v[CD_MAX_DIM], gv[CD_MAX_DIM];
            rand_vec(g, n);
            rand_vec(v, n);
            cd_mul(gv, g, v, n);
            double lhs = (double)cd_dot(gv, v, n);
            double rhs = (double)g[0] * (double)cd_norm2(v, n);
            double err = fabs(lhs - rhs);
            if (err > worst_id) worst_id = err;
        }
    }
    snprintf(msg, sizeof msg, "<g v, v> = Re(g)|v|^2 on random samples for n = 2..64 (max error %.1e)", worst_id);
    CHECK(worst_id < EPS, msg);

    int sdims[] = {4, 8, 16, 32};
    for (int i = 0; i < 4; i++) {
        int n = sdims[i];
        cd_real g[CD_MAX_DIM], v0[CD_MAX_DIM];
        double sd, rd;
        unit_imaginary(g, n);
        rand_vec(v0, n);
        integrate_rotational(n, g, v0, (cd_real)2, 1000, &sd, &rd);
        snprintf(msg, sizeof msg, "n=%d: pure imaginary g conserves speed (max deviation %.1e)", n, sd);
        CHECK(sd < EPS, msg);
    }

    for (int i = 0; i < 3; i++) {
        int n = (i == 0) ? 4 : (i == 1) ? 8 : 16;
        cd_real g[CD_MAX_DIM], v0[CD_MAX_DIM];
        double sd, rd;
        unit_imaginary(g, n);
        rand_vec(v0, n);
        integrate_rotational(n, g, v0, (cd_real)(2 * PI), 2000, &sd, &rd);
        if (n <= 8) {
            snprintf(msg, sizeof msg, "n=%d: motion is a pure circle, v returns after 2*pi (error %.1e)", n, rd);
            CHECK(rd < EPS, msg);
        } else {
            snprintf(msg, sizeof msg, "n=16: motion is NOT a pure circle, v does not return (distance %.3f)", rd);
            CHECK(rd > 0.01, msg);
        }
    }

    {
        int n = 16;
        cd_real g[CD_MAX_DIM], v0[CD_MAX_DIM], x0[CD_MAX_DIM];
        law_state s;
        law_config cfg = law_config_free(0);
        unit_imaginary(g, n);
        g[0] = (cd_real)0.3;
        rand_vec(v0, n);
        cd_zero(x0, n);
        law_recipe_rotational(&T2);
        law_params_clear(&P);
        law_params_set(&P, 0, g, n);
        state_set(&s, n, x0, v0);
        run(&T2, &P, n, &s, (cd_real)0.001, 1000, &cfg);
        double ratio = (double)cd_norm(s.v, n) / (double)cd_norm(v0, n);
        snprintf(msg, sizeof msg, "n=16: Re(g) = 0.3 scales speed by exp(0.3) (got %.6f, expected %.6f)", ratio, exp(0.3));
        CHECK(fabs(ratio - exp(0.3)) < EPS, msg);
    }

    {
        int n = 16;
        cd_real g[CD_MAX_DIM] = {0}, v0[CD_MAX_DIM] = {0}, w0[CD_MAX_DIM] = {0};
        double sd, rd;
        g[1] = 1; g[10] = -1;
        v0[4] = 1; v0[15] = 1;
        integrate_rotational(n, g, v0, (cd_real)2, 500, &sd, &rd);
        snprintf(msg, sizeof msg, "n=16: velocity along a zero-divisor direction never changes (change %.1e)", rd);
        CHECK(rd == 0, msg);
        w0[3] = 1;
        integrate_rotational(n, g, w0, (cd_real)2, 500, &sd, &rd);
        snprintf(msg, sizeof msg, "n=16: any other direction does move under the same law (change %.3f)", rd);
        CHECK(rd > 0.1, msg);
    }
}

static void test_nonlinear_and_conditional(void)
{
    printf("5) Non-linear and conditional laws\n");
    law_config cfg = law_config_free(0);
    law_state s;
    cd_real g[2] = {0, -10}, zero2[2] = {0, 0};

    law_recipe_drag(&T);
    law_params_clear(&P);
    law_params_set(&P, 0, g, 2);
    law_params_set_real(&P, 1, 1, 2);
    state_set(&s, 2, zero2, zero2);
    run(&T, &P, 2, &s, (cd_real)0.01, 2000, &cfg);
    snprintf(msg, sizeof msg, "quadratic drag: terminal velocity %.6f (expected %.6f)", (double)s.v[1], -sqrt(10.0));
    CHECK(fabs(s.v[1] + sqrt(10.0)) < EPS && fabs(s.v[0]) < EPS, msg);

    law_init(&T);
    int gp = law_param(&T, 0);
    int cond = law_sub(&T, law_norm(&T, law_x(&T)), law_const(&T, 5));
    int half = law_mul(&T, law_const(&T, (cd_real)0.5), gp);
    law_set_root(&T, law_if(&T, cond, gp, half));
    cd_real far_x[2] = {10, 0}, near_x[2] = {1, 0}, a[2];
    law_eval(&T, &P, 2, far_x, zero2, 0, a);
    CHECK(vdiff(a, g, 2) == 0, "outside the zone: full gravity");
    law_eval(&T, &P, 2, near_x, zero2, 0, a);
    cd_real hg[2] = {0, -5};
    CHECK(vdiff(a, hg, 2) == 0, "inside the zone: half gravity (law switches by position)");
}

static void test_params_override(void)
{
    printf("6) Parameter overrides (world -> region)\n");
    law_params base, region, merged;
    cd_real g[2] = {0, -9.8}, none[2] = {0, 0}, k[2] = {3, 0};
    law_params_clear(&base); law_params_clear(&region);
    law_params_set(&base, 0, g, 2);
    law_params_set(&base, 1, k, 2);
    law_params_set(&region, 0, none, 2);
    law_params_merge(&merged, &base, &region);
    CHECK(vdiff(merged.v[0], none, 2) == 0, "region overrides gravity");
    CHECK(vdiff(merged.v[1], k, 2) == 0, "parameters not overridden are inherited");
    CHECK((merged.set & 4u) == 0, "parameters set nowhere stay unset");
    law_params_merge(&base, &base, &region);
    CHECK(vdiff(base.v[0], none, 2) == 0, "merge works in place (output aliases base)");
}

static void test_tree_shape_matters(void)
{
    printf("7) Tree shape is the parenthesization\n");
    int dims[] = {4, 8};
    for (int d = 0; d < 2; d++) {
        int n = dims[d];
        cd_real a[CD_MAX_DIM], b[CD_MAX_DIM], c[CD_MAX_DIM];
        cd_real r1[CD_MAX_DIM], r2[CD_MAX_DIM], z[CD_MAX_DIM];
        rand_vec(a, n); rand_vec(b, n); rand_vec(c, n); cd_zero(z, n);
        law_params_clear(&P);
        law_params_set(&P, 0, a, n); law_params_set(&P, 1, b, n); law_params_set(&P, 2, c, n);

        law_init(&T);
        int A = law_param(&T, 0), B = law_param(&T, 1), C = law_param(&T, 2);
        law_set_root(&T, law_mul(&T, law_mul(&T, A, B), C));
        law_init(&T2);
        A = law_param(&T2, 0); B = law_param(&T2, 1); C = law_param(&T2, 2);
        law_set_root(&T2, law_mul(&T2, A, law_mul(&T2, B, C)));

        law_eval(&T, &P, n, z, z, 0, r1);
        law_eval(&T2, &P, n, z, z, 0, r2);
        double diff = vdiff(r1, r2, n);
        if (n == 4) {
            snprintf(msg, sizeof msg, "n=4: (AB)C = A(BC), shape does not matter (diff %.1e)", diff);
            CHECK(diff < EPS, msg);
        } else {
            snprintf(msg, sizeof msg, "n=8: (AB)C != A(BC), shape changes the law (diff %.3f)", diff);
            CHECK(diff > 0.01, msg);
        }
    }
}

static void test_modes(void)
{
    printf("8) Free and Strict modes\n");
    cd_real x0[2] = {1, 0}, zero2[2] = {0, 0};
    law_state s, before;

    law_init(&T);
    law_set_root(&T, law_mul(&T, law_param(&T, 0), law_x(&T)));
    law_params_clear(&P);
    law_params_set_real(&P, 0, -1e6, 2);

    law_config fr = law_config_free(0);
    state_set(&s, 2, x0, zero2);
    cd_status st = CD_OK;
    int steps = 0;
    for (; steps < 500; steps++) {
        before = s;
        st = law_advance(&T, &P, 2, &s, (cd_real)0.01, &fr);
        if (st != CD_OK) break;
    }
    snprintf(msg, sizeof msg, "Free: unstable law is caught after %d steps (%s)", steps, cd_status_name(st));
    CHECK(st == CD_ERR_NON_FINITE, msg);
    CHECK(law_state_finite(&s, 2) && memcmp(&s, &before, sizeof s) == 0,
          "Free: state is left finite and unchanged after the error");

    cd_real big[2] = {100, 0};
    law_recipe_constant(&T);
    law_params_clear(&P);
    law_params_set(&P, 0, big, 2);
    law_config cap = law_config_free(10);
    state_set(&s, 2, zero2, zero2);
    run(&T, &P, 2, &s, (cd_real)0.1, 100, &cap);
    snprintf(msg, sizeof msg, "Free: speed cap holds (|v| = %.9f)", (double)cd_norm(s.v, 2));
    CHECK(fabs((double)cd_norm(s.v, 2) - 10.0) < EPS, msg);

    law_init(&T);
    law_set_root(&T, law_mul(&T, law_param(&T, 0), law_x(&T)));
    law_params_clear(&P);
    law_params_set_real(&P, 0, -1e6, 2);
#ifdef CD_USE_FLOAT
    law_config sc = law_config_strict((cd_real)1e-3, (cd_real)1e-7);
#else
    law_config sc = law_config_strict((cd_real)1e-9, (cd_real)1e-9);
#endif
    state_set(&s, 2, x0, zero2);
    st = run(&T, &P, 2, &s, (cd_real)0.01, 100, &sc);
#ifdef CD_USE_FLOAT
    snprintf(msg, sizeof msg, "Strict (float): stiff law stays bounded and stable (|x| = %.3f, status %s)",
             fabs((double)s.x[0]), cd_status_name(st));
    CHECK(st == CD_OK && fabs(s.x[0]) < 1.5 && fabs(s.v[0]) < 1500.0, msg);
#else
    double ex = cos(1000.0), ev = -1000.0 * sin(1000.0);
    snprintf(msg, sizeof msg, "Strict: stiff law integrated (x = %.6f vs %.6f, v = %.3f vs %.3f)",
             (double)s.x[0], ex, (double)s.v[0], ev);
    CHECK(st == CD_OK && fabs(s.x[0] - ex) < 1e-3 && fabs(s.v[0] - ev) < 1.0, msg);
#endif

    law_state s2;
    state_set(&s, 2, x0, zero2);
    state_set(&s2, 2, x0, zero2);
    run(&T, &P, 2, &s, (cd_real)0.01, 10, &sc);
    run(&T, &P, 2, &s2, (cd_real)0.01, 10, &sc);
    CHECK(memcmp(&s, &s2, sizeof s) == 0, "Strict: two identical runs give bit-identical states");

    cd_real one[1] = {1}, z1[1] = {0};
    law_init(&T);
    int X = law_x(&T);
    law_set_root(&T, law_mul(&T, X, X));
    law_params_clear(&P);
    state_set(&s, 1, one, z1);
#ifdef CD_USE_FLOAT
    law_config sb = law_config_strict((cd_real)1e-3, (cd_real)1e-7);
#else
    law_config sb = law_config_strict((cd_real)1e-9, (cd_real)1e-9);
#endif
    st = CD_OK;
    for (int k = 0; k < 200 && st == CD_OK; k++) {
        before = s;
        st = law_advance(&T, &P, 1, &s, (cd_real)0.1, &sb);
    }
    snprintf(msg, sizeof msg, "Strict: finite-time blow-up reported as %s at t = %.3f", cd_status_name(st), (double)s.t);
    CHECK(st == CD_ERR_UNSTABLE && law_state_finite(&s, 1) && memcmp(&s, &before, sizeof s) == 0, msg);
}

static void test_extended_ops_and_verlet(void)
{
    printf("6) Extended tree ops (DIV, DOT, EXP, SIN/COS) and Symplectic Verlet (R4.2 - R4.3)\n");

    /* 1. التحقق من مطابقة أويلر في 16D: exp(i * pi) = -1 */
    {
        int n = 16;
        law_tree tr;
        law_params pm;
        law_init(&tr);
        law_params_clear(&pm);

        cd_real u[CD_MAX_DIM] = {0}, x0[CD_MAX_DIM] = {0}, v0[CD_MAX_DIM] = {0}, res[CD_MAX_DIM];
        u[7] = (cd_real)PI;
        law_params_set(&pm, 0, u, n);
        law_set_root(&tr, law_exp(&tr, law_param(&tr, 0)));

        cd_status st = law_eval(&tr, &pm, n, x0, v0, 0, res);
        double err = fabs((double)res[0] + 1.0);
        for (int i = 1; i < n; i++) err += fabs((double)res[i]);
        snprintf(msg, sizeof msg, "16D Euler's identity exp(i*pi) = -1: err = %.1e", err);
        CHECK(st == CD_OK && err < 1e-6, msg);
    }

    /* 2. التحقق من المطابقات التحليلية للسيدينيون الكامل في 16D: sin^2(x) + cos^2(x) = 1 و sqrt(x)^2 = x */
    {
        int n = 16;
        law_tree tr;
        law_params pm;
        law_init(&tr);
        law_params_clear(&pm);

        cd_real s16[CD_MAX_DIM], x0[CD_MAX_DIM] = {0}, v0[CD_MAX_DIM] = {0}, res[CD_MAX_DIM];
        rand_vec(s16, n);
        law_params_set(&pm, 0, s16, n);

        int p0 = law_param(&tr, 0);
        int sn = law_sin(&tr, p0);
        int cs = law_cos(&tr, p0);
        law_set_root(&tr, law_add(&tr, law_mul(&tr, sn, sn), law_mul(&tr, cs, cs)));

        law_eval(&tr, &pm, n, x0, v0, 0, res);
        double trig_err = fabs((double)res[0] - 1.0);
        for (int i = 1; i < n; i++) trig_err += fabs((double)res[i]);
        snprintf(msg, sizeof msg, "16D full sedenion sin^2(x) + cos^2(x) = 1: err = %.1e", trig_err);
        CHECK(trig_err < TOL_EXT, msg);

        law_init(&tr);
        int sq = law_sqrt(&tr, law_param(&tr, 0));
        law_set_root(&tr, law_mul(&tr, sq, sq));
        law_eval(&tr, &pm, n, x0, v0, 0, res);
        double sqrt_err = vdiff(res, s16, n);
        snprintf(msg, sizeof msg, "16D full sedenion sqrt(x)^2 = x: err = %.1e", sqrt_err);
        CHECK(sqrt_err < TOL_EXT, msg);
    }

    /* 3. التحقق من القسمة وسياسة الأخطاء */
    {
        law_tree tr;
        law_params pm;
        law_init(&tr);
        law_params_clear(&pm);
        cd_real x0[CD_MAX_DIM] = {0}, v0[CD_MAX_DIM] = {0}, res[CD_MAX_DIM];
        int c1 = law_const(&tr, 1);
        int c0 = law_const(&tr, 0);
        law_set_root(&tr, law_div(&tr, c1, c0));
        CHECK(law_eval(&tr, &pm, 4, x0, v0, 0, res) == CD_ERR_DIV_ZERO, "division by zero in tree -> CD_ERR_DIV_ZERO");
    }

    /* 4. التحقق من حفظ الطاقة عبر 5000 خطوة باستخدام Velocity Verlet لمدار نيوتني في 8D */
    {
        int n = 8;
        law_tree tr;
        law_params pm;
        law_recipe_newtonian(&tr);
        law_params_clear(&pm);
        law_params_set_real(&pm, 0, (cd_real)1.0, n);

        law_state s = {0};
        s.x[0] = (cd_real)1.0;
        s.v[1] = (cd_real)1.0;

        double E0 = 0.5 * (double)cd_norm2(s.v, n) - 1.0 / (double)cd_norm(s.x, n);
        double max_E_drift = 0.0;
        cd_real dt = (cd_real)0.01;

        for (int step = 0; step < 5000; step++) {
            cd_status st = law_verlet(&tr, &pm, n, &s, dt);
            if (st != CD_OK) { max_E_drift = 999.0; break; }
            double E = 0.5 * (double)cd_norm2(s.v, n) - 1.0 / (double)cd_norm(s.x, n);
            double drift = fabs(E - E0);
            if (drift > max_E_drift) max_E_drift = drift;
        }
        snprintf(msg, sizeof msg, "8D Newtonian orbit (5000 steps): Verlet energy drift = %.1e", max_E_drift);
        CHECK(max_E_drift < 1e-4, msg);
    }
}

static void test_forward_ad(void)
{
    printf("7) Forward-mode Automatic Differentiation in 16D (R4.4)\n");

    int n = 16;
    law_tree tr;
    law_params pm;
    law_init(&tr);
    law_params_clear(&pm);

    cd_real p0[CD_MAX_DIM], p1[CD_MAX_DIM], x[CD_MAX_DIM], v[CD_MAX_DIM] = {0}, dx[CD_MAX_DIM];
    rand_vec(p0, n);
    rand_vec(p1, n);
    rand_vec(x, n);
    rand_vec(dx, n);

    law_params_set(&pm, 0, p0, n);
    law_params_set(&pm, 1, p1, n);

    int n_p0  = law_param(&tr, 0);
    int n_p1  = law_param(&tr, 1);
    int n_x   = law_x(&tr);
    int t1    = law_mul(&tr, law_mul(&tr, n_p0, n_x), n_x);
    int t2    = law_mul(&tr, law_sin(&tr, law_norm(&tr, n_x)), n_p1);
    law_set_root(&tr, law_add(&tr, t1, t2));

    cd_real f_val[CD_MAX_DIM], df_ad[CD_MAX_DIM];
    cd_status st = law_eval_ad(&tr, &pm, n, x, v, 0, dx, NULL, 0, f_val, df_ad);

    double h = 1e-6;
    cd_real xp[CD_MAX_DIM], xm[CD_MAX_DIM], fp[CD_MAX_DIM], fm[CD_MAX_DIM];
    for (int i = 0; i < n; i++) {
        xp[i] = x[i] + (cd_real)h * dx[i];
        xm[i] = x[i] - (cd_real)h * dx[i];
    }
    law_eval(&tr, &pm, n, xp, v, 0, fp);
    law_eval(&tr, &pm, n, xm, v, 0, fm);

    double max_err = 0.0;
    for (int i = 0; i < n; i++) {
        double fd = ((double)fp[i] - (double)fm[i]) / (2.0 * h);
        double err = fabs((double)df_ad[i] - fd);
        if (err > max_err) max_err = err;
    }

    snprintf(msg, sizeof msg, "16D non-associative law AD vs central FD: max err = %.1e", max_err);
    CHECK(st == CD_OK && max_err < TOL_AD, msg);
}

#ifndef CD_USE_FLOAT
static double ad_rel_err(const law_tree *tr, const law_params *pm, int n,
                         const cd_real *x, const cd_real *dx)
{
    cd_real v[CD_MAX_DIM] = {0}, f[CD_MAX_DIM], df[CD_MAX_DIM];
    cd_real xp[CD_MAX_DIM], xm[CD_MAX_DIM], fp[CD_MAX_DIM], fm[CD_MAX_DIM];
    const double h = 1e-6;
    if (law_eval_ad(tr, pm, n, x, v, 0, dx, NULL, 0, f, df) != CD_OK) return 1e9;
    for (int i = 0; i < n; i++) { xp[i] = x[i] + (cd_real)h * dx[i]; xm[i] = x[i] - (cd_real)h * dx[i]; }
    law_eval(tr, pm, n, xp, v, 0, fp);
    law_eval(tr, pm, n, xm, v, 0, fm);
    double worst = 0;
    for (int i = 0; i < n; i++) {
        double fd = ((double)fp[i] - (double)fm[i]) / (2 * h);
        double e = fabs((double)df[i] - fd) / (1.0 + fabs(fd));
        if (e > worst) worst = e;
    }
    return worst;
}
#endif

/* Found by an independent audit of the first version. */
static void test_audit_law(void)
{
    printf("8) Found by audit: derivative of division in every dimension, long Kepler orbit\n");
#ifdef CD_USE_FLOAT
    printf("   (skipped in float builds: finite-difference references are below float resolution)\n");
#else
    int dims[] = {2, 4, 8, 16};
    for (int d = 0; d < 4; d++) {
        int n = dims[d];
        law_tree tr; law_params pm;
        cd_real p0[CD_MAX_DIM], p1[CD_MAX_DIM], x[CD_MAX_DIM], dx[CD_MAX_DIM];
        rand_vec(p0, n); rand_vec(p1, n); rand_vec(x, n); rand_vec(dx, n);
        x[0] += 2;
        law_params_clear(&pm);
        law_params_set(&pm, 0, p0, n);
        law_params_set(&pm, 1, p1, n);

        /* B depends on x (the case the old formula got wrong in 16D) */
        law_init(&tr);
        { int P = law_param(&tr, 0), X = law_x(&tr); law_set_root(&tr, law_div(&tr, P, X)); }
        double e1 = ad_rel_err(&tr, &pm, n, x, dx);

        /* x appears in both numerator and denominator */
        law_init(&tr);
        { int X = law_x(&tr), P0 = law_param(&tr, 0), P1 = law_param(&tr, 1);
          law_set_root(&tr, law_div(&tr, law_mul(&tr, P1, X), law_mul(&tr, P0, X))); }
        double e2 = ad_rel_err(&tr, &pm, n, x, dx);

        snprintf(msg, sizeof msg, "n=%d: derivative of P0/x is %.1e from central differences; of (P1*x)/(P0*x) is %.1e",
                 n, e1, e2);
        CHECK(e1 < 1e-6 && e2 < 1e-6, msg);
    }

    /* eccentric orbit (e = 0.51) over 100000 steps: the energy error must stay bounded */
    {
        int n = 2;
        law_tree tr; law_params pm; law_state s;
        law_recipe_newtonian(&tr);
        law_params_clear(&pm);
        law_params_set_real(&pm, 0, 1.0, n);
        memset(&s, 0, sizeof s);
        s.x[0] = 1; s.v[1] = 0.7;
        double E0 = 0.5 * (double)cd_norm2(s.v, n) - 1.0 / (double)cd_norm(s.x, n);
        double first = 0, last = 0, all = 0;
        const int N = 100000;
        int ok = 1;
        for (int k = 0; k < N; k++) {
            if (law_verlet(&tr, &pm, n, &s, (cd_real)0.005) != CD_OK) { ok = 0; break; }
            double E = 0.5 * (double)cd_norm2(s.v, n) - 1.0 / (double)cd_norm(s.x, n);
            double dr = fabs(E - E0);
            if (dr > all) all = dr;
            if (k < N / 10 && dr > first) first = dr;
            if (k >= N - N / 10 && dr > last) last = dr;
        }
        snprintf(msg, sizeof msg, "Kepler e=0.51, 100000 Verlet steps: energy error %.1e max, last 10%% / first 10%% = %.2f (bounded, no drift)",
                 all, last / first);
        CHECK(ok && all < 1e-3 && last / first < 1.5, msg);
    }
#endif
}

int main(void)
{
    printf("Scalar type: %s | max dim: %d | max nodes: %d\n\n",
           sizeof(cd_real) == 4 ? "float" : "double", CD_MAX_DIM, LAW_MAX_NODES);

    test_tree_structure();
    test_flexible_gravity();
    test_rotational();
    test_dimension_dependence();
    test_nonlinear_and_conditional();
    test_params_override();
    test_tree_shape_matters();
    test_modes();
    test_extended_ops_and_verlet();
    test_forward_ad();
    test_audit_law();

    printf("\nResult: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}