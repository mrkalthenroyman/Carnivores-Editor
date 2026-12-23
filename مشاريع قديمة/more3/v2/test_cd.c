/* اختبارات cd.h : تثبت الخصائص الجبرية لكل بُعد */
#include <stdio.h>
#include <stdint.h>
#include <math.h>
#include "policy.h"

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

/* مولّد أعداد عشوائية ثابت (xorshift): نتائج متطابقة في كل تشغيل */
static uint64_t g_rng = 0x9E3779B97F4A7C15ULL;
static double rnd(void)
{
    g_rng ^= g_rng << 13; g_rng ^= g_rng >> 7; g_rng ^= g_rng << 17;
    return (double)(g_rng >> 11) / 9007199254740992.0 * 2.0 - 1.0;
}
static void rand_vec(cd_real *x, int n)
{
    for (int i = 0; i < n; i++) x[i] = (cd_real)rnd();
}

static double max_diff(const cd_real *a, const cd_real *b, int n)
{
    double m = 0;
    for (int i = 0; i < n; i++) {
        double d = fabs((double)a[i] - (double)b[i]);
        if (d > m) m = d;
    }
    return m;
}

/* أكبر انحراف عن قانون التجميع (xy)z = x(yz) على عينات عشوائية */
static double assoc_error(int n)
{
    cd_real x[CD_MAX_DIM], y[CD_MAX_DIM], z[CD_MAX_DIM];
    cd_real l[CD_MAX_DIM], r[CD_MAX_DIM], t[CD_MAX_DIM];
    double worst = 0;
    for (int k = 0; k < 200; k++) {
        rand_vec(x, n); rand_vec(y, n); rand_vec(z, n);
        cd_mul(t, x, y, n); cd_mul(l, t, z, n);
        cd_mul(t, y, z, n); cd_mul(r, x, t, n);
        double d = max_diff(l, r, n);
        if (d > worst) worst = d;
    }
    return worst;
}

/* انحراف قانون البديل (x x) y = x (x y) */
static double alt_error(int n)
{
    cd_real x[CD_MAX_DIM], y[CD_MAX_DIM];
    cd_real l[CD_MAX_DIM], r[CD_MAX_DIM], t[CD_MAX_DIM];
    double worst = 0;
    for (int k = 0; k < 200; k++) {
        rand_vec(x, n); rand_vec(y, n);
        cd_mul(t, x, x, n); cd_mul(l, t, y, n);
        cd_mul(t, x, y, n); cd_mul(r, x, t, n);
        double d = max_diff(l, r, n);
        if (d > worst) worst = d;
    }
    return worst;
}

/* انحراف |xy| = |x||y| */
static double norm_mult_error(int n)
{
    cd_real x[CD_MAX_DIM], y[CD_MAX_DIM], p[CD_MAX_DIM];
    double worst = 0;
    for (int k = 0; k < 200; k++) {
        rand_vec(x, n); rand_vec(y, n);
        cd_mul(p, x, y, n);
        double d = fabs((double)cd_norm(p, n)
                        - (double)cd_norm(x, n) * (double)cd_norm(y, n));
        if (d > worst) worst = d;
    }
    return worst;
}

/* انحراف x * x^-1 = 1 */
static double inverse_error(int n)
{
    cd_real x[CD_MAX_DIM], xi[CD_MAX_DIM], p[CD_MAX_DIM], one[CD_MAX_DIM];
    cd_one(one, n);
    double worst = 0;
    for (int k = 0; k < 200; k++) {
        rand_vec(x, n);
        if (!cd_inv(xi, x, n)) continue;
        cd_mul(p, x, xi, n);
        double d = max_diff(p, one, n);
        if (d > worst) worst = d;
        cd_mul(p, xi, x, n);
        d = max_diff(p, one, n);
        if (d > worst) worst = d;
    }
    return worst;
}

/*
 * يبحث عن قواسم صفر بالشكل (e_i ± e_j)(e_k ± e_l) = 0
 * ويعيد 1 إذا وجد، مع طباعة أول مثال.
 */
static int find_zero_divisor(int n, int verbose)
{
    cd_real a[CD_MAX_DIM], b[CD_MAX_DIM], p[CD_MAX_DIM];
    for (int i = 1; i < n; i++)
    for (int j = i + 1; j < n; j++)
    for (int s1 = -1; s1 <= 1; s1 += 2)
    for (int k = 1; k < n; k++)
    for (int l = k + 1; l < n; l++)
    for (int s2 = -1; s2 <= 1; s2 += 2) {
        cd_zero(a, n); a[i] = 1; a[j] = (cd_real)s1;
        cd_zero(b, n); b[k] = 1; b[l] = (cd_real)s2;
        cd_mul(p, a, b, n);
        if (cd_norm2(p, n) < 1e-24) {
            if (verbose)
                printf("         example: (e%d %c e%d) * (e%d %c e%d) = 0\n",
                       i, s1 > 0 ? '+' : '-', j, k, s2 > 0 ? '+' : '-', l);
            return 1;
        }
    }
    return 0;
}

/* جدول الضرب: كل e_i * e_j يجب أن يساوي ± عنصر أساس واحد */
static int check_signed_basis_table(int n)
{
    cd_real a[CD_MAX_DIM], b[CD_MAX_DIM], p[CD_MAX_DIM];
    for (int i = 0; i < n; i++)
    for (int j = 0; j < n; j++) {
        cd_basis(a, n, i); cd_basis(b, n, j);
        cd_mul(p, a, b, n);
        int nz = 0; double mag = 0;
        for (int k = 0; k < n; k++)
            if (fabs((double)p[k]) > 1e-12) { nz++; mag = fabs((double)p[k]); }
        if (nz != 1 || fabs(mag - 1.0) > 1e-12) return 0;
    }
    return 1;
}

int main(void)
{
    cd_real a[CD_MAX_DIM], b[CD_MAX_DIM], p[CD_MAX_DIM], q[CD_MAX_DIM];
    char msg[160];

    printf("Scalar type: %s | max dim: %d\n\n",
           sizeof(cd_real) == 4 ? "float" : "double", CD_MAX_DIM);

    printf("1) Complex numbers (n=2)\n");
    cd_basis(a, 2, 1);
    cd_mul(p, a, a, 2);
    CHECK(p[0] == -1 && p[1] == 0, "i * i = -1");

    printf("2) Quaternions (n=4)\n");
    cd_basis(a, 4, 1); cd_basis(b, 4, 2);
    cd_mul(p, a, b, 4); cd_mul(q, b, a, 4);
    CHECK(p[3] == 1 && q[3] == -1, "i*j = k and j*i = -k (non-commutative)");

    printf("3) Commutativity\n");
    {
        int ok2 = 1, ok4 = 1;
        cd_real x[CD_MAX_DIM], y[CD_MAX_DIM], l[CD_MAX_DIM], r[CD_MAX_DIM];
        for (int k = 0; k < 50; k++) {
            rand_vec(x, 2); rand_vec(y, 2);
            cd_mul(l, x, y, 2); cd_mul(r, y, x, 2);
            if (max_diff(l, r, 2) > EPS) ok2 = 0;
            rand_vec(x, 4); rand_vec(y, 4);
            cd_mul(l, x, y, 4); cd_mul(r, y, x, 4);
            if (max_diff(l, r, 4) > EPS) ok4 = 0;
        }
        CHECK(ok2, "complex numbers are commutative");
        CHECK(!ok4, "quaternions are non-commutative");
    }

    printf("4) Associativity (xy)z = x(yz)\n");
    {
        int dims[] = {1, 2, 4};
        for (int i = 0; i < 3; i++) {
            snprintf(msg, sizeof msg, "n=%d associative (max error %.2e)",
                     dims[i], assoc_error(dims[i]));
            CHECK(assoc_error(dims[i]) < EPS, msg);
        }
        snprintf(msg, sizeof msg, "n=8 non-associative (deviation %.3f)", assoc_error(8));
        CHECK(assoc_error(8) > 0.01, msg);
        snprintf(msg, sizeof msg, "n=16 non-associative (deviation %.3f)", assoc_error(16));
        CHECK(assoc_error(16) > 0.01, msg);
    }

    printf("5) Alternative law (xx)y = x(xy)\n");
    snprintf(msg, sizeof msg, "n=8 alternative (error %.2e)", alt_error(8));
    CHECK(alt_error(8) < EPS, msg);
    snprintf(msg, sizeof msg, "n=16 not alternative (deviation %.3f)", alt_error(16));
    CHECK(alt_error(16) > 0.01, msg);

    printf("6) Norm multiplicativity |xy| = |x||y|\n");
    {
        int dims[] = {1, 2, 4, 8};
        for (int i = 0; i < 4; i++) {
            snprintf(msg, sizeof msg, "n=%d holds (error %.2e)",
                     dims[i], norm_mult_error(dims[i]));
            CHECK(norm_mult_error(dims[i]) < EPS, msg);
        }
        snprintf(msg, sizeof msg, "n=16 fails (deviation %.3f)", norm_mult_error(16));
        CHECK(norm_mult_error(16) > 1e-3, msg);
    }

    printf("7) Zero divisors\n");
    CHECK(!find_zero_divisor(8, 0),  "n=8: no zero divisors of the searched form");
    CHECK(find_zero_divisor(16, 1),  "n=16: zero divisors exist (two nonzero numbers with product 0)");

    printf("8) Inverse x * x^-1 = 1\n");
    {
        int dims[] = {1, 2, 4, 8, 16, 32, 64};
        for (int i = 0; i < 7; i++) {
            if (dims[i] > CD_MAX_DIM) continue;
            snprintf(msg, sizeof msg, "n=%d (error %.2e)", dims[i], inverse_error(dims[i]));
            CHECK(inverse_error(dims[i]) < EPS, msg);
        }
    }

    printf("9) Multiplication table: every e_i * e_j = +/- one basis element\n");
    {
        int dims[] = {2, 4, 8, 16, 32};
        for (int i = 0; i < 5; i++) {
            if (dims[i] > CD_MAX_DIM) continue;
            snprintf(msg, sizeof msg, "n=%d (%d entries)", dims[i], dims[i] * dims[i]);
            CHECK(check_signed_basis_table(dims[i]), msg);
        }
    }

    printf("10) Left-multiplication matrix: M*y = x*y\n");
    {
        int dims[] = {4, 8, 16, 32};
        for (int d = 0; d < 4; d++) {
            int n = dims[d];
            if (n > CD_MAX_DIM) continue;
            cd_real x[CD_MAX_DIM], y[CD_MAX_DIM], M[CD_MAX_DIM * CD_MAX_DIM];
            cd_real direct[CD_MAX_DIM], viaM[CD_MAX_DIM];
            rand_vec(x, n); rand_vec(y, n);
            cd_mul(direct, x, y, n);
            cd_left_matrix(M, x, n);
            for (int i = 0; i < n; i++) {
                cd_real s = 0;
                for (int j = 0; j < n; j++) s += M[i * n + j] * y[j];
                viaM[i] = s;
            }
            snprintf(msg, sizeof msg, "n=%d (error %.2e)", n, max_diff(direct, viaM, n));
            CHECK(max_diff(direct, viaM, n) < EPS, msg);
        }
    }

    printf("11) Memory aliasing: x = x*y\n");
    {
        cd_real x[16], y[16], ref[16];
        rand_vec(x, 16); rand_vec(y, 16);
        cd_mul(ref, x, y, 16);
        cd_mul(x, x, y, 16);
        CHECK(max_diff(x, ref, 16) < EPS, "output aliasing an input gives the correct result");
    }

    printf("12) Explicit table: e_i * e_j = s(i,j) * e_(i XOR j), every entry\n");
    {
        for (int n = 2; n <= CD_MAX_DIM; n *= 2) {
            long bad = 0, plus = 0, minus = 0;
            static cd_real ea[CD_MAX_DIM], eb[CD_MAX_DIM], ep[CD_MAX_DIM];
            for (int i = 0; i < n; i++)
                for (int j = 0; j < n; j++) {
                    cd_basis(ea, n, i); cd_basis(eb, n, j);
                    cd_mul(ep, ea, eb, n);
                    int nz = 0, idx = -1; cd_real v = 0;
                    for (int k = 0; k < n; k++) if (ep[k] != 0) { nz++; idx = k; v = ep[k]; }
                    int s = cd_basis_sign(i, j, n);
                    if (nz != 1 || idx != (i ^ j) || v != (cd_real)s) bad++;
                    if (s > 0) plus++; else minus++;
                }
            long N = n;
            snprintf(msg, sizeof msg, "n=%d: all %ld entries are +-e_(i XOR j) with the closed-form sign (%ld mismatches); %ld positive = n(n+1)/2, %ld negative = n(n-1)/2",
                     n, N * N, bad, plus, minus);
            CHECK(bad == 0 && plus == N * (N + 1) / 2 && minus == N * (N - 1) / 2, msg);
        }
    }
    {
        static signed char tbl[CD_MAX_DIM * CD_MAX_DIM];
        CHECK(cd_sign_table(tbl, 16) == 1 && tbl[0] == 1 && tbl[1 * 16 + 1] == -1 && tbl[3 * 16 + 5] == cd_basis_sign(3, 5, 16),
              "cd_sign_table fills the 16 x 16 table (e_0 is the identity, e_i*e_i = -1)");
        CHECK(cd_sign_table(tbl, 3) == 0, "cd_sign_table rejects n = 3");
    }
    {
        static signed char tbl[CD_MAX_DIM * CD_MAX_DIM];
        for (int n = 2; n <= CD_MAX_DIM; n *= 2) {
            cd_sign_table(tbl, n);
            double worst = 0;
            int exact = 1;
            for (int k = 0; k < 60; k++) {
                cd_real x[CD_MAX_DIM], y[CD_MAX_DIM], r1[CD_MAX_DIM], r2[CD_MAX_DIM];
                rand_vec(x, n); rand_vec(y, n);
                cd_mul(r1, x, y, n); cd_mul_tab(r2, x, y, n, tbl);
                double d = max_diff(r1, r2, n);
                if (d > worst) worst = d;
                for (int i = 0; i < n; i++) {                 /* small integers: exact in both */
                    x[i] = (cd_real)((int)(rnd() * 5.99));
                    y[i] = (cd_real)((int)(rnd() * 5.99));
                }
                cd_mul(r1, x, y, n); cd_mul_tab(r2, x, y, n, tbl);
                for (int i = 0; i < n; i++) if (r1[i] != r2[i]) exact = 0;
            }
            snprintf(msg, sizeof msg, "n=%d: table-driven multiply equals cd_mul (random error %.1e; integer inputs bit-identical: %s)",
                     n, worst, exact ? "yes" : "NO");
            CHECK(worst < EPS && exact, msg);
        }
    }

    printf("13) Signed basis elements (negative numbers) and zero divisors in 16D\n");
    {
        static cd_real v[32][16];
        for (int i = 0; i < 16; i++) { cd_basis(v[i], 16, i); cd_neg(v[16 + i], v[i], 16); }
        int distinct = 1;
        for (int a = 0; a < 32; a++) for (int b = a + 1; b < 32; b++)
            if (max_diff(v[a], v[b], 16) == 0) distinct = 0;
        CHECK(distinct, "16 axes with their negatives give 32 distinct signed basis elements");

        int ok = 1;
        for (int i = 0; i < 16; i++) for (int j = 0; j < 16; j++) {
            cd_real ei[16], ej[16], nei[16], nej[16], p1[16], p2[16], p3[16], np1[16];
            cd_basis(ei, 16, i); cd_basis(ej, 16, j); cd_neg(nei, ei, 16); cd_neg(nej, ej, 16);
            cd_mul(p1, ei, ej, 16); cd_mul(p2, ei, nej, 16); cd_mul(p3, nei, nej, 16);
            cd_neg(np1, p1, 16);
            if (max_diff(p2, np1, 16) != 0 || max_diff(p3, p1, 16) != 0) ok = 0;
        }
        CHECK(ok, "e_i*(-e_j) = -(e_i*e_j) and (-e_i)*(-e_j) = e_i*e_j for all 256 pairs");

        int ok2 = 1;
        for (int k = 0; k < 100; k++) {
            cd_real x[16], y[16], nx[16], ny[16], p[16], q[16], z[16], zero[16] = {0};
            rand_vec(x, 16); rand_vec(y, 16);
            cd_neg(nx, x, 16); cd_neg(ny, y, 16);
            cd_add(z, x, nx, 16);
            cd_mul(p, nx, ny, 16); cd_mul(q, x, y, 16);
            if (max_diff(z, zero, 16) != 0 || max_diff(p, q, 16) != 0) ok2 = 0;
        }
        CHECK(ok2, "x + (-x) = 0 and (-x)(-y) = xy for random sedenions (exact)");
    }
    {
        for (int nn = 8; nn <= 16; nn *= 2) {
            long ordered = 0;
            cd_real a[CD_MAX_DIM], b[CD_MAX_DIM], p[CD_MAX_DIM];
            for (int i = 1; i < nn; i++) for (int j = i + 1; j < nn; j++) for (int s1 = -1; s1 <= 1; s1 += 2)
            for (int k = 1; k < nn; k++) for (int l = k + 1; l < nn; l++) for (int s2 = -1; s2 <= 1; s2 += 2) {
                cd_zero(a, nn); a[i] = 1; a[j] = (cd_real)s1;
                cd_zero(b, nn); b[k] = 1; b[l] = (cd_real)s2;
                cd_mul(p, a, b, nn);
                if (cd_norm2(p, nn) == 0) ordered++;
            }
            snprintf(msg, sizeof msg, "n=%d: %ld ordered pairs (e_i +- e_j)(e_k +- e_l) = 0 (measured: 0 in 8D, 336 in 16D)", nn, ordered);
            CHECK(ordered == (nn == 8 ? 0 : 336), msg);
        }
    }

    printf("14) Invalid dimensions are rejected instead of crashing or returning garbage\n");
    {
        cd_real x[16], y[16], out[16];
        for (int i = 0; i < 16; i++) { x[i] = (cd_real)(i + 1); y[i] = (cd_real)(16 - i); out[i] = 777; }
        cd_mul(out, x, y, 0);
        CHECK(out[0] == 777, "cd_mul with n = 0 returns and leaves the output untouched (used to crash)");
        cd_mul(out, x, y, 3);
        CHECK(out[0] == 0 && out[1] == 0 && out[2] == 0, "cd_mul with n = 3 returns zeros (used to return garbage silently)");
        for (int i = 0; i < 16; i++) out[i] = 777;
        cd_mul(out, x, y, 2 * CD_MAX_DIM);
        CHECK(out[0] == 777, "cd_mul with n > CD_MAX_DIM leaves the output untouched");
        CHECK(cd_mul_s(out, x, y, 0) == CD_ERR_DIM && cd_mul_s(out, x, y, 3) == CD_ERR_DIM &&
              cd_mul_s(out, x, y, 100) == CD_ERR_DIM, "cd_mul_s reports CD_ERR_DIM for n = 0, 3, 100");
        cd_real ref[16];
        CHECK(cd_mul_s(out, x, y, 16) == CD_OK && (cd_mul(ref, x, y, 16), max_diff(out, ref, 16) == 0),
              "cd_mul_s with n = 16 gives the same result as cd_mul");
    }

    printf("\nResult: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}