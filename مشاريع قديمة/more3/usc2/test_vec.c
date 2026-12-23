/* Tests for policy.h and vec.h (output is ASCII English on purpose) */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include "vec.h"

static int g_fail = 0, g_pass = 0;

#define CHECK(cond, msg) do { \
    if (cond) { g_pass++; printf("  [ok]   %s\n", msg); } \
    else      { g_fail++; printf("  [FAIL] %s\n", msg); } \
} while (0)

#ifdef CD_USE_FLOAT
#define EPS 1e-3
#else
#define EPS 1e-9
#endif

#define PI 3.14159265358979323846

static uint64_t g_rng = 0xD1B54A32D192ED03ULL;
static double rnd(void)
{
    g_rng ^= g_rng << 13; g_rng ^= g_rng >> 7; g_rng ^= g_rng << 17;
    return (double)(g_rng >> 11) / 9007199254740992.0 * 2.0 - 1.0;
}
static void rand_vec(cd_real *x, int n)
{
    for (int i = 0; i < n; i++) x[i] = (cd_real)rnd();
}

#define MM (CD_MAX_DIM * CD_MAX_DIM)
static cd_real A[MM], B[MM], C[MM], W[MM];

static double vec_diff(const cd_real *a, const cd_real *b, int n)
{
    double m = 0;
    for (int i = 0; i < n; i++) {
        double d = fabs((double)a[i] - (double)b[i]);
        if (d > m) m = d;
    }
    return m;
}

static void test_division(void)
{
    cd_status st;
    cd_real r;
    volatile cd_real zero = 0, negzero = -(cd_real)0;
    char msg[160];

    printf("1) Division by zero policies\n");

    r = cd_rdiv(1, zero, CD_DIV_IEEE, &st);
    CHECK(isinf(r) && r > 0 && st == CD_OK, "IEEE: 1/0 = +inf");
    r = cd_rdiv(-1, zero, CD_DIV_IEEE, &st);
    CHECK(isinf(r) && r < 0 && st == CD_OK, "IEEE: -1/0 = -inf");
    r = cd_rdiv(1, negzero, CD_DIV_IEEE, &st);
    CHECK(isinf(r) && r < 0, "IEEE: 1/-0 = -inf (sign of zero respected)");
    r = cd_rdiv(0, zero, CD_DIV_IEEE, &st);
    CHECK(isnan(r) && st == CD_OK, "IEEE: 0/0 = NaN");

    r = cd_rdiv(1, zero, CD_DIV_PROJECTIVE, &st);
    CHECK(isinf(r) && r > 0 && st == CD_OK, "PROJECTIVE: 1/0 = inf");
    r = cd_rdiv(-1, zero, CD_DIV_PROJECTIVE, &st);
    CHECK(isinf(r) && r > 0 && st == CD_OK, "PROJECTIVE: -1/0 = the same unsigned inf");
    r = cd_rdiv(0, zero, CD_DIV_PROJECTIVE, &st);
    CHECK(isnan(r) && st == CD_ERR_INDETERMINATE, "PROJECTIVE: 0/0 is indeterminate");

    r = cd_rdiv(1, zero, CD_DIV_ERROR, &st);
    CHECK(r == 0 && st == CD_ERR_DIV_ZERO, "ERROR: 1/0 reports CD_ERR_DIV_ZERO and returns 0");

    {
        int ok = 1;
        for (int p = 0; p < 3; p++) {
            r = cd_rdiv(6, 3, (cd_div_policy)p, &st);
            if (r != 2 || st != CD_OK) ok = 0;
        }
        CHECK(ok, "ordinary division 6/3 = 2 under every policy");
    }

    CHECK(strcmp(cd_status_name(CD_ERR_DIV_ZERO), "CD_ERR_DIV_ZERO") == 0,
          "status codes have stable names (future log keys)");

    printf("2) Normalize under each policy\n");
    {
        cd_real x[2] = {3, 4}, o[3];
        st = vec_normalize(o, x, 2, CD_DIV_ERROR);
        snprintf(msg, sizeof msg, "(3,4) -> (0.6,0.8), error %.2e", vec_diff(o, (cd_real[]){0.6, 0.8}, 2));
        CHECK(st == CD_OK && vec_diff(o, (cd_real[]){0.6, 0.8}, 2) < EPS, msg);

        cd_real z[3] = {0, 0, 0};
        st = vec_normalize(o, z, 3, CD_DIV_IEEE);
        CHECK(isnan(o[0]) && st == CD_OK, "zero vector, IEEE: components become NaN");
        st = vec_normalize(o, z, 3, CD_DIV_PROJECTIVE);
        CHECK(st == CD_ERR_INDETERMINATE, "zero vector, PROJECTIVE: indeterminate");
        st = vec_normalize(o, z, 3, CD_DIV_ERROR);
        CHECK(st == CD_ERR_DIV_ZERO && o[0] == 0 && o[1] == 0 && o[2] == 0,
              "zero vector, ERROR: CD_ERR_DIV_ZERO and zero output");
    }
}

static void test_matrix_basics(void)
{
    printf("3) Matrix basics\n");
    {
        cd_real S[4] = {0, 1, 1, 0}, w[4];
        cd_real D[9] = {2, 0, 0, 0, 3, 0, 0, 0, 4}, w9[9];
        CHECK(fabs((double)mat_det(S, 2, w) + 1.0) < EPS, "det of swap matrix = -1");
        CHECK(fabs((double)mat_det(D, 3, w9) - 24.0) < EPS, "det diag(2,3,4) = 24");
        mat_identity(A, 5);
        CHECK(fabs((double)mat_det(A, 5, W) - 1.0) < EPS, "det of identity = 1");
    }
    {
        cd_real x[5], ref[5], M[25];
        rand_vec(x, 5); rand_vec(M, 25);
        mat_vec(ref, M, x, 5);
        mat_vec(x, M, x, 5);
        CHECK(vec_diff(x, ref, 5) < EPS, "mat_vec works when output aliases input");
    }
}

static void test_planes(void)
{
    char msg[160];
    printf("4) Rotation planes\n");

    CHECK(cd_plane_count(2) == 1 && cd_plane_count(3) == 3 &&
          cd_plane_count(4) == 6 && cd_plane_count(16) == 120,
          "plane count n(n-1)/2: 1, 3, 6 and 120 for n = 2, 3, 4, 16");
    {
        static int seen[16][16];
        int ok = 1, i, j;
        for (int k = 0; k < 120; k++) {
            if (!cd_plane_axes(16, k, &i, &j) || i >= j || seen[i][j]) { ok = 0; break; }
            seen[i][j] = 1;
        }
        CHECK(ok && !cd_plane_axes(16, 120, &i, &j),
              "n=16: the 120 plane indices map to 120 distinct axis pairs");
    }

    int dims[] = {2, 3, 4, 5, 8, 16};
    for (int d = 0; d < 6; d++) {
        int n = dims[d], i = 0, j = 1;
        double worst_orth = 0, worst_det = 0, worst_norm = 0;
        for (int k = 0; k < cd_plane_count(n); k++) {
            cd_real x[CD_MAX_DIM], y[CD_MAX_DIM];
            if (!cd_plane_axes(n, k, &i, &j)) { worst_orth = 1e9; break; }
            mat_rot_axes(A, n, i, j, (cd_real)(rnd() * PI));
            double e = mat_orthogonality_error(A, n);
            if (e > worst_orth) worst_orth = e;
            e = fabs((double)mat_det(A, n, W) - 1.0);
            if (e > worst_det) worst_det = e;
            rand_vec(x, n);
            mat_vec(y, A, x, n);
            e = fabs((double)cd_norm(y, n) - (double)cd_norm(x, n));
            if (e > worst_norm) worst_norm = e;
        }
        snprintf(msg, sizeof msg,
                 "n=%d: all %d plane rotations orthogonal (%.1e), det=+1 (%.1e), norm kept (%.1e)",
                 n, cd_plane_count(n), worst_orth, worst_det, worst_norm);
        CHECK(worst_orth < EPS && worst_det < EPS && worst_norm < EPS, msg);
    }
}

static void test_rotation_laws(void)
{
    char msg[160];
    printf("5) Rotation laws\n");

    {
        cd_real e0[2] = {1, 0}, r[2];
        mat_rot_axes(A, 2, 0, 1, (cd_real)(PI / 2));
        mat_vec(r, A, e0, 2);
        CHECK(fabs((double)r[0]) < EPS && fabs((double)r[1] - 1.0) < EPS,
              "rotating e0 by pi/2 in plane (0,1) gives e1");
    }
    {
        mat_rot_axes(A, 4, 0, 1, (cd_real)(2 * PI));
        mat_identity(B, 4);
        CHECK(vec_diff(A, B, 16) < EPS, "rotation by 2*pi is the identity");
    }
    {
        mat_rot_axes(A, 5, 1, 3, (cd_real)0.4);
        mat_rot_axes(B, 5, 1, 3, (cd_real)0.9);
        mat_mul(C, A, B, 5);
        mat_rot_axes(A, 5, 1, 3, (cd_real)1.3);
        snprintf(msg, sizeof msg, "same plane: R(0.4) R(0.9) = R(1.3) (error %.1e)", vec_diff(A, C, 25));
        CHECK(vec_diff(A, C, 25) < EPS, msg);
    }
    {
        cd_real e3[5] = {0, 0, 0, 1}, r[5];
        mat_rot_axes(A, 5, 0, 1, (cd_real)0.7);
        mat_vec(r, A, e3, 5);
        CHECK(vec_diff(r, e3, 5) == 0, "axis outside the plane stays fixed");
    }
    {
        mat_rot_axes(A, 3, 0, 1, (cd_real)0.7);
        mat_rot_axes(B, 3, 1, 2, (cd_real)0.9);
        mat_mul(C, A, B, 3);  mat_mul(W, B, A, 3);
        snprintf(msg, sizeof msg, "planes sharing an axis do NOT commute (difference %.3f)", vec_diff(C, W, 9));
        CHECK(vec_diff(C, W, 9) > 0.01, msg);

        mat_rot_axes(A, 4, 0, 1, (cd_real)0.7);
        mat_rot_axes(B, 4, 2, 3, (cd_real)0.9);
        mat_mul(C, A, B, 4);  mat_mul(W, B, A, 4);
        CHECK(vec_diff(C, W, 16) < EPS, "disjoint planes (0,1) and (2,3) commute");
    }
}

static void test_general_plane(void)
{
    char msg[160];
    printf("6) Rotation in an arbitrary plane\n");

    const int n = 16;
    cd_real a[CD_MAX_DIM], b[CD_MAX_DIM], u[CD_MAX_DIM], v[CD_MAX_DIM];
    cd_real r[CD_MAX_DIM], expect[CD_MAX_DIM];
    cd_status st;

    rand_vec(a, n); rand_vec(b, n);
    st = vec_plane_basis(u, v, a, b, n);
    CHECK(st == CD_OK && fabs((double)cd_dot(u, v, n)) < EPS &&
          fabs((double)cd_norm(u, n) - 1.0) < EPS && fabs((double)cd_norm(v, n) - 1.0) < EPS,
          "Gram-Schmidt gives an orthonormal pair in 16D");

    cd_real t = (cd_real)0.8;
    st = mat_rot_plane(A, n, u, v, t);
    mat_vec(r, A, u, n);
    for (int i = 0; i < n; i++)
        expect[i] = (cd_real)cos((double)t) * u[i] + (cd_real)sin((double)t) * v[i];
    snprintf(msg, sizeof msg, "R*u = cos(t)*u + sin(t)*v (error %.1e)", vec_diff(r, expect, n));
    CHECK(st == CD_OK && vec_diff(r, expect, n) < EPS, msg);

    snprintf(msg, sizeof msg, "16D plane rotation is orthogonal (%.1e) with det=+1",
             mat_orthogonality_error(A, n));
    CHECK(mat_orthogonality_error(A, n) < EPS && fabs((double)mat_det(A, n, W) - 1.0) < EPS, msg);

    {
        cd_real e0[4] = {1, 0, 0, 0}, e1[4] = {0, 1, 0, 0};
        mat_rot_plane(A, 4, e0, e1, (cd_real)0.5);
        mat_rot_axes(B, 4, 0, 1, (cd_real)0.5);
        CHECK(vec_diff(A, B, 16) < EPS, "plane (e0,e1) equals the axis-plane rotation");
    }

    st = vec_plane_basis(u, v, a, a, n);
    CHECK(st == CD_ERR_DEGENERATE, "parallel vectors -> CD_ERR_DEGENERATE");
    {
        cd_real p[3] = {1, 0, 0}, q[3] = {1, 0, 0};
        st = mat_rot_plane(A, 3, p, q, (cd_real)0.5);
        CHECK(st == CD_ERR_NOT_ORTHONORMAL, "non-orthogonal pair -> CD_ERR_NOT_ORTHONORMAL");
    }

    /* 20 successive random rotations in 16D: is the product still a proper rotation? */
    mat_identity(A, n);
    for (int k = 0; k < 20; k++) {
        rand_vec(a, n); rand_vec(b, n);
        vec_plane_basis(u, v, a, b, n);
        mat_rot_plane(B, n, u, v, (cd_real)(rnd() * PI));
        mat_mul(C, B, A, n);
        for (int i = 0; i < n * n; i++) A[i] = C[i];
    }
    snprintf(msg, sizeof msg, "product of 20 random 16D rotations: orthogonality %.1e, det error %.1e",
             mat_orthogonality_error(A, n), fabs((double)mat_det(A, n, W) - 1.0));
    CHECK(mat_orthogonality_error(A, n) < EPS && fabs((double)mat_det(A, n, W) - 1.0) < EPS, msg);
}

/*
 * Link with phase 1: left-multiplication by a UNIT number is a pure rotation
 * only in dimensions 2, 4, 8 (the normed division algebras, where |xy|=|x||y|).
 * In 16D (sedenions) it distorts lengths, which is what makes a law such as
 * a = g (x) v behave strangely there, and worth experimenting with.
 */
static void test_left_matrix_link(void)
{
    char msg[160];
    printf("7) Link with cd_left_matrix (law a = g (x) v)\n");

    {
        cd_real i2[2] = {0, 1};
        cd_left_matrix(A, i2, 2);
        mat_rot_axes(B, 2, 0, 1, (cd_real)(PI / 2));
        CHECK(vec_diff(A, B, 4) < EPS, "n=2: multiplying by i is a 90-degree rotation");
    }

    int dims[] = {4, 8};
    for (int d = 0; d < 2; d++) {
        int n = dims[d];
        cd_real x[CD_MAX_DIM];
        rand_vec(x, n);
        cd_scale(x, x, (cd_real)1 / cd_norm(x, n), n);
        cd_left_matrix(A, x, n);
        snprintf(msg, sizeof msg, "n=%d: left-multiplication by a unit number is a rotation (orth %.1e, det %.6f)",
                 n, mat_orthogonality_error(A, n), (double)mat_det(A, n, W));
        CHECK(mat_orthogonality_error(A, n) < EPS && fabs((double)mat_det(A, n, W) - 1.0) < EPS, msg);
    }
    {
        int n = 16;
        cd_real x[CD_MAX_DIM];
        rand_vec(x, n);
        cd_scale(x, x, (cd_real)1 / cd_norm(x, n), n);
        cd_left_matrix(A, x, n);
        snprintf(msg, sizeof msg, "n=16: left-multiplication by a unit sedenion is NOT a rotation (orthogonality error %.3f)",
                 mat_orthogonality_error(A, n));
        CHECK(mat_orthogonality_error(A, n) > 0.01, msg);
    }
}

int main(void)
{
    printf("Scalar type: %s | max dim: %d\n\n",
           sizeof(cd_real) == 4 ? "float" : "double", CD_MAX_DIM);

    test_division();
    test_matrix_basics();
    test_planes();
    test_rotation_laws();
    test_general_plane();
    test_left_matrix_link();

    printf("\nResult: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}