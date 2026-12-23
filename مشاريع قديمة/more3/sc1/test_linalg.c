/* Tests for linalg.h (output is ASCII English on purpose) */
#include <stdio.h>
#include <stdint.h>
#include <math.h>
#include "linalg.h"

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

static uint64_t g_rng = 0x123456789ABCDEF0ULL;
static double rnd(void)
{
    g_rng ^= g_rng << 13; g_rng ^= g_rng >> 7; g_rng ^= g_rng << 17;
    return (double)(g_rng >> 11) / 9007199254740992.0 * 2.0 - 1.0;
}

static char msg[200];

static void test_solve_and_inv(void)
{
    printf("1) Linear solver (A*x = b) and matrix inverse (R3.2)\n");

    int dims[] = {1, 3, 4, 8, 16};
    for (int d = 0; d < 5; d++) {
        int n = dims[d];
        cd_real A[CD_MAX_DIM * CD_MAX_DIM];
        cd_real b[CD_MAX_DIM], x[CD_MAX_DIM], Ax[CD_MAX_DIM];
        cd_real inv[CD_MAX_DIM * CD_MAX_DIM], prod[CD_MAX_DIM * CD_MAX_DIM];
        cd_real work[2 * CD_MAX_DIM * CD_MAX_DIM];

        /* مصفوفة عشوائية مهيمنة قطرياً لضمان عدم التفرد */
        for (int i = 0; i < n; i++) {
            for (int j = 0; j < n; j++) {
                A[i * n + j] = (cd_real)rnd();
            }
            A[i * n + i] += (cd_real)(n + 2);
            b[i] = (cd_real)rnd();
        }

        cd_status st_s = mat_solve(x, A, b, n, work);
        mat_vec(Ax, A, x, n);
        double res_err = 0;
        for (int i = 0; i < n; i++) {
            double e = fabs((double)Ax[i] - (double)b[i]);
            if (e > res_err) res_err = e;
        }
        snprintf(msg, sizeof msg, "n=%d: mat_solve ||A*x - b|| = %.1e", n, res_err);
        CHECK(st_s == CD_OK && res_err < EPS, msg);

        cd_status st_i = mat_inv(inv, A, n, work);
        mat_mul(prod, A, inv, n);
        double inv_err = 0;
        for (int i = 0; i < n; i++) {
            for (int j = 0; j < n; j++) {
                double target = (i == j) ? 1.0 : 0.0;
                double e = fabs((double)prod[i * n + j] - target);
                if (e > inv_err) inv_err = e;
            }
        }
        snprintf(msg, sizeof msg, "n=%d: mat_inv ||A*A^-1 - I|| = %.1e", n, inv_err);
        CHECK(st_i == CD_OK && inv_err < EPS, msg);
    }

    /* اختبار تشخيص المصفوفة المنفردة (Singular) */
    cd_real S[9] = {1, 2, 3,  2, 4, 6,  7, 8, 9}; /* الصف الثاني ضعف الأول */
    cd_real b3[3] = {1, 2, 3}, x3[3], inv3[9], work3[18];
    CHECK(mat_solve(x3, S, b3, 3, work3) == CD_ERR_DEGENERATE, "singular matrix in mat_solve -> CD_ERR_DEGENERATE");
    CHECK(mat_inv(inv3, S, 3, work3) == CD_ERR_DEGENERATE, "singular matrix in mat_inv -> CD_ERR_DEGENERATE");
}

static void test_eigen_sym(void)
{
    printf("2) Symmetric eigenvalues and eigenvectors - Jacobi (R3.3)\n");

    int dims[] = {2, 4, 8, 16};
    for (int d = 0; d < 4; d++) {
        int n = dims[d];
        cd_real M[CD_MAX_DIM * CD_MAX_DIM], A[CD_MAX_DIM * CD_MAX_DIM];
        cd_real vals[CD_MAX_DIM], vecs[CD_MAX_DIM * CD_MAX_DIM];
        cd_real work[CD_MAX_DIM * CD_MAX_DIM];

        /* بناء مصفوفة متناظرة A = M^T * M */
        for (int i = 0; i < n * n; i++) M[i] = (cd_real)rnd();
        for (int i = 0; i < n; i++) {
            for (int j = 0; j < n; j++) {
                cd_real sum = (cd_real)0;
                for (int k = 0; k < n; k++) sum += M[k * n + i] * M[k * n + j];
                A[i * n + j] = sum;
            }
        }

        cd_status st = mat_eigen_sym(vals, vecs, A, n, work);

        /* التحقق من معيار القبول: A*v = lambda*v */
        double max_eig_err = 0;
        for (int col = 0; col < n; col++) {
            cd_real v[CD_MAX_DIM], Av[CD_MAX_DIM];
            for (int r = 0; r < n; r++) v[r] = vecs[r * n + col];
            mat_vec(Av, A, v, n);
            for (int r = 0; r < n; r++) {
                double e = fabs((double)Av[r] - (double)(vals[col] * v[r]));
                if (e > max_eig_err) max_eig_err = e;
            }
        }

        /* التحقق من تعامد المتجهات الذاتية V^T * V = I */
        double orth_err = mat_orthogonality_error(vecs, n);

        snprintf(msg, sizeof msg, "n=%d: A*v = lambda*v (err %.1e), orth err %.1e",
                 n, max_eig_err, orth_err);
        CHECK(st == CD_OK && max_eig_err < EPS && orth_err < EPS, msg);
    }
}

static void test_qr_and_lstsq(void)
{
    printf("3) QR decomposition and Least Squares (R3.4)\n");

    int m = 16, n = 6;
    cd_real A[CD_MAX_DIM * CD_MAX_DIM];
    cd_real Q[CD_MAX_DIM * CD_MAX_DIM], R[CD_MAX_DIM * CD_MAX_DIM];
    cd_real b[CD_MAX_DIM], x[CD_MAX_DIM];
    cd_real work[CD_MAX_DIM * CD_MAX_DIM + CD_MAX_DIM * CD_MAX_DIM];

    for (int i = 0; i < m * n; i++) A[i] = (cd_real)rnd();
    for (int i = 0; i < m; i++) b[i] = (cd_real)rnd();

    cd_status st_qr = mat_qr(Q, R, A, m, n);

    /* التحقق من A = Q * R */
    double recon_err = 0;
    for (int i = 0; i < m; i++) {
        for (int j = 0; j < n; j++) {
            cd_real sum = (cd_real)0;
            for (int k = 0; k < n; k++) sum += Q[i * n + k] * R[k * n + j];
            double e = fabs((double)sum - (double)A[i * n + j]);
            if (e > recon_err) recon_err = e;
        }
    }

    /* التحقق من تعامد الأعمدة Q^T * Q = I_n */
    double orth_err = 0;
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            double dot = 0;
            for (int r = 0; r < m; r++) dot += (double)Q[r * n + i] * (double)Q[r * n + j];
            double target = (i == j) ? 1.0 : 0.0;
            double e = fabs(dot - target);
            if (e > orth_err) orth_err = e;
        }
    }

    snprintf(msg, sizeof msg, "m=%d, n=%d: ||A - Q*R|| = %.1e, ||Q^T*Q - I|| = %.1e",
             m, n, recon_err, orth_err);
    CHECK(st_qr == CD_OK && recon_err < EPS && orth_err < EPS, msg);

    /* التحقق من المربعات الصغرى: A^T * (A*x - b) = 0 */
    cd_status st_ls = mat_lstsq(x, A, b, m, n, work);
    cd_real res[CD_MAX_DIM];
    for (int i = 0; i < m; i++) {
        cd_real ax = (cd_real)0;
        for (int j = 0; j < n; j++) ax += A[i * n + j] * x[j];
        res[i] = ax - b[i];
    }
    double normal_eq_err = 0;
    for (int j = 0; j < n; j++) {
        double dot = 0;
        for (int i = 0; i < m; i++) dot += (double)A[i * n + j] * (double)res[i];
        if (fabs(dot) > normal_eq_err) normal_eq_err = fabs(dot);
    }

    snprintf(msg, sizeof msg, "m=%d, n=%d: lstsq ||A^T*(A*x - b)|| = %.1e", m, n, normal_eq_err);
    CHECK(st_ls == CD_OK && normal_eq_err < EPS, msg);
}

static void test_rotations_and_exp_log(void)
{
    printf("4) Rotations (from_to, reortho) and exp/log/slerp in 16D (R3.6 - R3.8)\n");

    int n = 16;
    cd_real a[CD_MAX_DIM], b[CD_MAX_DIM], Ra[CD_MAX_DIM];
    cd_real R[CD_MAX_DIM * CD_MAX_DIM];

    for (int i = 0; i < n; i++) { a[i] = (cd_real)rnd(); b[i] = (cd_real)rnd(); }
    vec_normalize(a, a, n, CD_DIV_ERROR);
    vec_normalize(b, b, n, CD_DIV_ERROR);

    /* اختبار R3.6: mat_rot_from_to */
    cd_status st_ft = mat_rot_from_to(R, a, b, n);
    mat_vec(Ra, R, a, n);
    double dir_err = 0;
    for (int i = 0; i < n; i++) {
        double e = fabs((double)Ra[i] - (double)b[i]);
        if (e > dir_err) dir_err = e;
    }
    double orth_err = mat_orthogonality_error(R, n);
    snprintf(msg, sizeof msg, "16D mat_rot_from_to: ||R*a - b|| = %.1e, orth = %.1e", dir_err, orth_err);
    CHECK(st_ft == CD_OK && dir_err < EPS && orth_err < EPS, msg);

    /* اختبار R3.6: حالة التعاكس التام b = -a */
    cd_real neg_a[CD_MAX_DIM];
    cd_neg(neg_a, a, n);
    st_ft = mat_rot_from_to(R, a, neg_a, n);
    mat_vec(Ra, R, a, n);
    dir_err = 0;
    for (int i = 0; i < n; i++) {
        double e = fabs((double)Ra[i] - (double)neg_a[i]);
        if (e > dir_err) dir_err = e;
    }
    snprintf(msg, sizeof msg, "16D mat_rot_from_to (antiparallel b=-a): err = %.1e", dir_err);
    CHECK(st_ft == CD_OK && dir_err < EPS && mat_orthogonality_error(R, n) < EPS, msg);

    /* اختبار R3.6: mat_reorthogonalize بعد تشويه متعمد */
    for (int i = 0; i < n * n; i++) R[i] += (cd_real)1e-3 * (cd_real)rnd();
    mat_reorthogonalize(R, n);
    double reorth_err = mat_orthogonality_error(R, n);
    snprintf(msg, sizeof msg, "16D mat_reorthogonalize: orth err after noise = %.1e", reorth_err);
    CHECK(reorth_err < EPS, msg);

    /* اختبار R3.7 و R3.8: exp(Omega) = R و log(R) = Omega في 16D */
    cd_real Omega[CD_MAX_DIM * CD_MAX_DIM], R_exp[CD_MAX_DIM * CD_MAX_DIM];
    cd_real Omega_log[CD_MAX_DIM * CD_MAX_DIM];
    cd_real work[8 * CD_MAX_DIM * CD_MAX_DIM];

    /* بناء مصفوفة متخالفة التناظر Omega = 0.5 * (M - M^T) */
    cd_real M[CD_MAX_DIM * CD_MAX_DIM];
    for (int i = 0; i < n * n; i++) M[i] = (cd_real)(0.15 * rnd());
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            Omega[i * n + j] = (cd_real)0.5 * (M[i * n + j] - M[j * n + i]);
        }
    }

    cd_status st_exp = mat_exp(R_exp, Omega, n, work);
    double exp_orth = mat_orthogonality_error(R_exp, n);
    snprintf(msg, sizeof msg, "16D mat_exp(skew-sym): orth err = %.1e", exp_orth);
    CHECK(st_exp == CD_OK && exp_orth < EPS, msg);

    cd_status st_log = mat_log_rot(Omega_log, R_exp, n, work);
    double log_err = 0;
    for (int i = 0; i < n * n; i++) {
        double e = fabs((double)Omega_log[i] - (double)Omega[i]);
        if (e > log_err) log_err = e;
    }
    snprintf(msg, sizeof msg, "16D mat_log_rot(exp(Omega)): ||log(exp(Omega)) - Omega|| = %.1e", log_err);
    CHECK(st_log == CD_OK && log_err < 1e-7, msg);

    /* اختبار R3.8: الاستيفاء الكروي mat_slerp عند t = 0.5 بحيث R(0.5)^2 == R1 */
    cd_real R0[CD_MAX_DIM * CD_MAX_DIM], R_mid[CD_MAX_DIM * CD_MAX_DIM], R_sq[CD_MAX_DIM * CD_MAX_DIM];
    mat_identity(R0, n);
    cd_status st_sl = mat_slerp(R_mid, R0, R_exp, (cd_real)0.5, n, work);
    mat_mul(R_sq, R_mid, R_mid, n);

    double slerp_err = 0;
    for (int i = 0; i < n * n; i++) {
        double e = fabs((double)R_sq[i] - (double)R_exp[i]);
        if (e > slerp_err) slerp_err = e;
    }
    snprintf(msg, sizeof msg, "16D mat_slerp(t=0.5): ||R(0.5)^2 - R1|| = %.1e", slerp_err);
    CHECK(st_sl == CD_OK && slerp_err < 1e-7, msg);
}

static void test_cd_inv_and_solve(void)
{
    printf("5) Cayley-Dickson policy inverse (R1.6) and left solver a*x = b (R1.7)\n");

    /* اختبار R1.6: cd_inv_p على العنصر الصفري بسياسات مختلفة */
    cd_real zero4[CD_MAX_DIM] = {0}, out4[CD_MAX_DIM];
    CHECK(cd_inv_p(out4, zero4, 4, CD_DIV_ERROR) == CD_ERR_DIV_ZERO,
          "cd_inv_p(0, ERROR) -> CD_ERR_DIV_ZERO");
    CHECK(cd_inv_p(out4, zero4, 4, CD_DIV_PROJECTIVE) == CD_ERR_INDETERMINATE,
          "cd_inv_p(0, PROJECTIVE) -> CD_ERR_INDETERMINATE");

    /* اختبار R1.7: حل a * x = b في n = 8 و n = 16 */
    int dims[] = {4, 8, 16};
    for (int d = 0; d < 3; d++) {
        int n = dims[d];
        cd_real a[CD_MAX_DIM], b[CD_MAX_DIM], x[CD_MAX_DIM], ax[CD_MAX_DIM];
        cd_real work[2 * CD_MAX_DIM * CD_MAX_DIM];

        for (int i = 0; i < n; i++) { a[i] = (cd_real)rnd(); b[i] = (cd_real)rnd(); }

        cd_status st = cd_solve_left(x, a, b, n, work);
        cd_mul(ax, a, x, n);

        double err = 0;
        for (int i = 0; i < n; i++) {
            double e = fabs((double)ax[i] - (double)b[i]);
            if (e > err) err = e;
        }
        snprintf(msg, sizeof msg, "n=%d: cd_solve_left ||a*x - b|| = %.1e", n, err);
        CHECK(st == CD_OK && err < EPS, msg);
    }

    /* اختبار قاسم الصفر في 16D */
    cd_real zd[CD_MAX_DIM] = {0}, b16[CD_MAX_DIM] = {0}, x16[CD_MAX_DIM];
    cd_real work16[2 * CD_MAX_DIM * CD_MAX_DIM];
    zd[1] = (cd_real)1; zd[10] = (cd_real)-1;
    b16[0] = (cd_real)1;
    CHECK(cd_solve_left(x16, zd, b16, 16, work16) == CD_ERR_DEGENERATE,
          "16D zero-divisor in cd_solve_left -> CD_ERR_DEGENERATE");
}

#ifdef CD_USE_FLOAT
#define TOL_ROT   1e-3
#define TOL_LOOSE 1e-2
#else
#define TOL_ROT   1e-9
#define TOL_LOOSE 1e-9
#endif
#define PI 3.14159265358979323846

static cd_real SA[CD_MAX_DIM * CD_MAX_DIM], SB[CD_MAX_DIM * CD_MAX_DIM], SC[CD_MAX_DIM * CD_MAX_DIM];
static cd_real SW[8 * CD_MAX_DIM * CD_MAX_DIM];

static double mdiff(const cd_real *a, const cd_real *b, int count)
{
    double m = 0;
    for (int i = 0; i < count; i++) {
        double d = fabs((double)a[i] - (double)b[i]);
        if (d > m) m = d;
    }
    return m;
}

static void random_rotation(cd_real *R, int n, int planes)
{
    cd_real a[CD_MAX_DIM], b[CD_MAX_DIM], u[CD_MAX_DIM], v[CD_MAX_DIM];
    mat_identity(R, n);
    for (int k = 0; k < planes; k++) {
        for (int i = 0; i < n; i++) { a[i] = (cd_real)rnd(); b[i] = (cd_real)rnd(); }
        vec_plane_basis(u, v, a, b, n);
        mat_rot_plane(SA, n, u, v, (cd_real)(rnd() * 2.9));
        mat_mul(SB, SA, R, n);
        for (int i = 0; i < n * n; i++) R[i] = SB[i];
    }
}

/* Cases below were found by an independent audit of the first version. */
static void test_robustness(void)
{
    printf("6) Robustness found by audit: small angles, scale invariance, edge cases\n");

    /* mat_rot_from_to used to treat angles below ~1.4e-4 rad as the identity */
    {
        int n = 16;
        cd_real a[CD_MAX_DIM], b0[CD_MAX_DIM], v[CD_MAX_DIM], b[CD_MAX_DIM], Ra[CD_MAX_DIM];
        for (int i = 0; i < n; i++) { a[i] = (cd_real)rnd(); b0[i] = (cd_real)rnd(); }
        vec_normalize(a, a, n, CD_DIV_ERROR);
        double d = cd_dot(b0, a, n);
        for (int i = 0; i < n; i++) v[i] = b0[i] - (cd_real)d * a[i];
        vec_normalize(v, v, n, CD_DIV_ERROR);

        double angles[] = {1e-3, 1e-5, 1e-8, PI - 1e-5};
        const char *names[] = {"1e-3", "1e-5", "1e-8", "pi-1e-5"};
        double worst = 0;
        int all_ok = 1;
        for (int k = 0; k < 4; k++) {
            double t = angles[k];
            for (int i = 0; i < n; i++) b[i] = (cd_real)(cos(t) * (double)a[i] + sin(t) * (double)v[i]);
            if (mat_rot_from_to(SA, a, b, n) != CD_OK) { all_ok = 0; continue; }
            mat_vec(Ra, SA, a, n);
            double e = mdiff(Ra, b, n);
            if (e > worst) worst = e;
            (void)names[k];
        }
        snprintf(msg, sizeof msg, "16D mat_rot_from_to for angles 1e-3, 1e-5, 1e-8, pi-1e-5: max |R*a - b| = %.1e", worst);
        CHECK(all_ok && worst < TOL_ROT, msg);
    }

    /* absolute singularity thresholds used to reject well-conditioned tiny matrices */
    {
        double scales[] = {1e-6, 1e-13, 1e-15, 1e12};
        int ok = 1;
        double worst = 0;
        for (int k = 0; k < 4; k++) {
            cd_real A[16] = {0}, b[4] = {1, 2, 3, 4}, x[4], inv[16], prod[16];
            for (int i = 0; i < 4; i++) A[i * 4 + i] = (cd_real)scales[k];
            if (mat_solve(x, A, b, 4, SW) != CD_OK) { ok = 0; continue; }
            for (int i = 0; i < 4; i++) {
                double e = fabs((double)x[i] * scales[k] / (double)b[i] - 1.0);
                if (e > worst) worst = e;
            }
            if (mat_inv(inv, A, 4, SW) != CD_OK) { ok = 0; continue; }
            mat_mul(prod, A, inv, 4);
            cd_real I4[16] = {0}; for (int i = 0; i < 4; i++) I4[i * 4 + i] = 1;
            double e = mdiff(prod, I4, 16);
            if (e > worst) worst = e;
        }
        snprintf(msg, sizeof msg, "mat_solve / mat_inv accept s*I for s = 1e-6, 1e-13, 1e-15, 1e12 (max error %.1e)", worst);
        CHECK(ok && worst < TOL_ROT, msg);
    }

    /* Jacobi convergence threshold used to be absolute */
    {
        int n = 6;
        double scales[] = {1e-12, 1e-6, 1e6, 1e12};
        double worst = 0;
        int all_ok = 1;
        for (int k = 0; k < 4; k++) {
            cd_real S[36], vals[6], vecs[36], work[36];
            for (int i = 0; i < n; i++)
                for (int j = i; j < n; j++) { cd_real r = (cd_real)(rnd() * scales[k]); S[i * n + j] = r; S[j * n + i] = r; }
            if (mat_eigen_sym(vals, vecs, S, n, work) != CD_OK) { all_ok = 0; continue; }
            for (int c = 0; c < n; c++) {
                cd_real vv[6], Av[6];
                for (int r = 0; r < n; r++) vv[r] = vecs[r * n + c];
                mat_vec(Av, S, vv, n);
                for (int r = 0; r < n; r++) {
                    double e = fabs((double)Av[r] - (double)vals[c] * (double)vv[r]) / scales[k];
                    if (e > worst) worst = e;
                }
            }
        }
        snprintf(msg, sizeof msg, "mat_eigen_sym at scales 1e-12 .. 1e12: max RELATIVE residual %.1e", worst);
        CHECK(all_ok && worst < TOL_ROT, msg);
    }

    /* QR rank test is relative to the column length */
    {
        int m = 8, n = 4;
        cd_real A[32], Q[32], R[16];
        for (int i = 0; i < m * n; i++) A[i] = (cd_real)(rnd() * 1e-12);
        cd_status st = mat_qr(Q, R, A, m, n);
        double orth = 0;
        for (int i = 0; i < n; i++)
            for (int j = 0; j < n; j++) {
                double dot = 0;
                for (int r = 0; r < m; r++) dot += (double)Q[r * n + i] * (double)Q[r * n + j];
                double e = fabs(dot - (i == j ? 1.0 : 0.0));
                if (e > orth) orth = e;
            }
        snprintf(msg, sizeof msg, "mat_qr on a matrix with entries ~1e-12: Q^T Q = I (error %.1e)", orth);
        CHECK(st == CD_OK && orth < TOL_ROT, msg);
    }

    /* least squares: fit a line to exact data y = 2 + 3 t (spec criterion R3.4) */
    {
        int m = 10, n = 2;
        cd_real A[20], b[10], x[2], work[40];
        for (int i = 0; i < m; i++) { A[i * 2] = 1; A[i * 2 + 1] = (cd_real)i; b[i] = (cd_real)(2 + 3 * i); }
        cd_status st = mat_lstsq(x, A, b, m, n, work);
        snprintf(msg, sizeof msg, "least squares recovers the line y = 2 + 3t: (%.9f, %.9f)", (double)x[0], (double)x[1]);
        CHECK(st == CD_OK && fabs((double)x[0] - 2) < TOL_ROT && fabs((double)x[1] - 3) < TOL_ROT, msg);
    }

    /* mat_log_rot / mat_exp across dimensions and angles */
    {
        int dims[] = {2, 3, 4, 8, 16};
        for (int d = 0; d < 5; d++) {
            int n = dims[d];
            double worst = 0;
            int all_ok = 1;
            double angles[] = {0.5, 1.5, 2.5, 3.0};
            for (int k = 0; k < 4; k++) {
                cd_real a[CD_MAX_DIM], b[CD_MAX_DIM], u[CD_MAX_DIM], v[CD_MAX_DIM];
                if (n == 2) { cd_zero(u, 2); u[0] = 1; cd_zero(v, 2); v[1] = 1; }
                else {
                    for (int i = 0; i < n; i++) { a[i] = (cd_real)rnd(); b[i] = (cd_real)rnd(); }
                    vec_plane_basis(u, v, a, b, n);
                }
                mat_rot_plane(SA, n, u, v, (cd_real)angles[k]);
                if (mat_log_rot(SB, SA, n, SW) != CD_OK) { all_ok = 0; continue; }
                mat_exp(SC, SB, n, SW);
                double e = mdiff(SC, SA, n * n);
                if (e > worst) worst = e;
            }
            snprintf(msg, sizeof msg, "n=%d: exp(log(R)) = R for angles 0.5 .. 3.0 (max error %.1e)", n, worst);
            CHECK(all_ok && worst < TOL_LOOSE, msg);
        }
        cd_real I4[16], Om[16];
        mat_identity(I4, 4);
        mat_log_rot(Om, I4, 4, SW);
        double mx = 0; for (int i = 0; i < 16; i++) if (fabs((double)Om[i]) > mx) mx = fabs((double)Om[i]);
        CHECK(mx < TOL_ROT, "log(identity) = 0");
#ifndef CD_USE_FLOAT
        {
            cd_real u[4] = {1, 0, 0, 0}, v[4] = {0, 1, 0, 0}, Om4[16];
            mat_rot_plane(SA, 4, u, v, (cd_real)PI);
            CHECK(mat_log_rot(Om4, SA, 4, SW) == CD_ERR_DEGENERATE,
                  "rotation by exactly pi: principal log is not unique -> CD_ERR_DEGENERATE (documented)");
        }
#endif
    }

    /* slerp: endpoints, midpoint, and constant angular speed (spec criterion R3.8) */
    {
        int dims[] = {3, 8, 16};
        for (int d = 0; d < 3; d++) {
            int n = dims[d];
            double w0 = 0, w1 = 0, wm = 0;
            int fails = 0;
            for (int trial = 0; trial < 20; trial++) {
                static cd_real R0[CD_MAX_DIM * CD_MAX_DIM], R1[CD_MAX_DIM * CD_MAX_DIM];
                static cd_real Rt[CD_MAX_DIM * CD_MAX_DIM], Rh[CD_MAX_DIM * CD_MAX_DIM];
                static cd_real T1[CD_MAX_DIM * CD_MAX_DIM], T2[CD_MAX_DIM * CD_MAX_DIM], T3[CD_MAX_DIM * CD_MAX_DIM];
                random_rotation(R0, n, 3);
                random_rotation(R1, n, 3);
                if (mat_slerp(Rt, R0, R1, 0, n, SW) != CD_OK) { fails++; continue; }
                double e0 = mdiff(Rt, R0, n * n);
                if (mat_slerp(Rt, R0, R1, 1, n, SW) != CD_OK) { fails++; continue; }
                double e1 = mdiff(Rt, R1, n * n);
                if (mat_slerp(Rh, R0, R1, (cd_real)0.5, n, SW) != CD_OK) { fails++; continue; }
                mat_transpose(T1, R0, n); mat_mul(T2, T1, Rh, n); mat_mul(T3, T2, T2, n); mat_mul(SA, T1, R1, n);
                double em = mdiff(T3, SA, n * n);
                if (e0 > w0) w0 = e0;
                if (e1 > w1) w1 = e1;
                if (em > wm) wm = em;
            }
            snprintf(msg, sizeof msg, "n=%d slerp over 20 random pairs: t=0 error %.1e, t=1 error %.1e, midpoint error %.1e, failures %d",
                     n, w0, w1, wm, fails);
            CHECK(fails == 0 && w0 < TOL_LOOSE && w1 < TOL_LOOSE && wm < TOL_LOOSE, msg);
        }
        {
            int n = 4;
            static cd_real R0[16], R1[16], Ra[16], Rb[16], Rc[16], Rel[16], O1[16], O2[16];
            random_rotation(R0, n, 3);
            random_rotation(R1, n, 3);
            mat_slerp(Ra, R0, R1, (cd_real)0.25, n, SW);
            mat_slerp(Rb, R0, R1, (cd_real)0.50, n, SW);
            mat_slerp(Rc, R0, R1, (cd_real)0.75, n, SW);
            mat_transpose(SA, Ra, n); mat_mul(Rel, SA, Rb, n); mat_log_rot(O1, Rel, n, SW);
            mat_mul(Rel, SA, Rc, n);                           mat_log_rot(O2, Rel, n, SW);
            double f1 = 0, f2 = 0;
            for (int i = 0; i < 16; i++) { f1 += (double)O1[i] * O1[i]; f2 += (double)O2[i] * O2[i]; }
            double ratio = sqrt(f2) / sqrt(f1);
            snprintf(msg, sizeof msg, "constant angular speed: angle(0.25 -> 0.75) / angle(0.25 -> 0.5) = %.6f (expected 2)", ratio);
            CHECK(fabs(ratio - 2.0) < TOL_LOOSE, msg);
        }
    }

    /* 1e5 compositions accumulate error; reorthogonalization restores it (spec R3.6) */
    {
        int n = 8;
        static cd_real R[64], T[64];
        mat_identity(R, n);
        for (int k = 0; k < 100000; k++) {
            int i = (int)(((uint64_t)(rnd() * 1e9 + 1e9)) % n), j = (int)(((uint64_t)(rnd() * 1e9 + 1e9)) % n);
            if (i == j) j = (j + 1) % n;
            mat_rot_axes(SA, n, i, j, (cd_real)(rnd() * 0.3));
            mat_mul(T, SA, R, n);
            for (int q = 0; q < n * n; q++) R[q] = T[q];
        }
        double before = mat_orthogonality_error(R, n);
        mat_reorthogonalize(R, n);
        double after = mat_orthogonality_error(R, n);
#ifdef CD_USE_FLOAT
        double lim = 1e-5;
#else
        double lim = 1e-12;
#endif
        snprintf(msg, sizeof msg, "after 100000 compositions orthogonality error %.1e; after mat_reorthogonalize %.1e", before, after);
        CHECK(after < lim, msg);
    }

    /* vector interpolation (spec R3.8): nlerp and slerp */
    {
        int dims[] = {2, 3, 16};
        for (int d = 0; d < 3; d++) {
            int n = dims[d];
            cd_real a[CD_MAX_DIM], b[CD_MAX_DIM], o[CD_MAX_DIM], u[CD_MAX_DIM];
            for (int i = 0; i < n; i++) { a[i] = (cd_real)rnd(); b[i] = (cd_real)rnd(); }
            vec_normalize(a, a, n, CD_DIV_ERROR);
            vec_normalize(b, b, n, CD_DIV_ERROR);

            vec_slerp(o, a, b, 0, n);
            double e0 = mdiff(o, a, n);
            vec_slerp(o, a, b, 1, n);
            double e1 = mdiff(o, b, n);

            /* constant angular speed: angle(a, out(t)) = t * omega */
            double ca = cd_dot(a, b, n), omega;
            {
                cd_real vv[CD_MAX_DIM];
                for (int i = 0; i < n; i++) vv[i] = b[i] - (cd_real)ca * a[i];
                omega = atan2((double)cd_norm(vv, n), ca);
            }
            double worst_speed = 0, worst_norm = 0;
            for (int k = 1; k <= 9; k++) {
                double tt = k / 10.0;
                vec_slerp(o, a, b, (cd_real)tt, n);
                double co = cd_dot(a, o, n);
                for (int i = 0; i < n; i++) u[i] = o[i] - (cd_real)co * a[i];
                double ang = atan2((double)cd_norm(u, n), co);
                double es = fabs(ang - tt * omega);
                double en = fabs((double)cd_norm(o, n) - 1.0);
                if (es > worst_speed) worst_speed = es;
                if (en > worst_norm) worst_norm = en;
            }

            vec_nlerp(o, a, b, 0, n);
            double n0 = mdiff(o, a, n);
            vec_nlerp(o, a, b, 1, n);
            double n1 = mdiff(o, b, n);
            vec_nlerp(o, a, b, (cd_real)0.5, n);
            double nn = fabs((double)cd_norm(o, n) - 1.0);

            snprintf(msg, sizeof msg, "n=%d vec_slerp: endpoints %.1e / %.1e, angular-speed error %.1e, unit norm %.1e; vec_nlerp: endpoints %.1e / %.1e, unit norm %.1e",
                     n, e0, e1, worst_speed, worst_norm, n0, n1, nn);
            CHECK(e0 < TOL_ROT && e1 < TOL_ROT && worst_speed < TOL_ROT && worst_norm < TOL_ROT &&
                  n0 < TOL_ROT && n1 < TOL_ROT && nn < TOL_ROT, msg);
        }
        cd_real a[3] = {1, 0, 0}, na[3] = {-1, 0, 0}, o[3], zero[3] = {0, 0, 0};
        CHECK(vec_slerp(o, a, na, (cd_real)0.5, 3) == CD_ERR_DEGENERATE, "slerp between opposite directions -> CD_ERR_DEGENERATE");
        CHECK(vec_nlerp(o, a, na, (cd_real)0.5, 3) == CD_ERR_DEGENERATE, "nlerp midpoint of opposite directions is zero -> CD_ERR_DEGENERATE");
        CHECK(vec_slerp(o, a, zero, (cd_real)0.5, 3) == CD_ERR_DEGENERATE, "slerp with a zero vector -> CD_ERR_DEGENERATE");
        CHECK(vec_slerp(o, a, a, (cd_real)0.5, 3) == CD_OK && mdiff(o, a, 3) < TOL_ROT, "slerp between identical directions returns that direction");
    }

    /* inverse of zero is consistent with scalar division (n = 1) */
    {
        cd_real z[1] = {0}, out[1];
        cd_status st;
        st = cd_inv_p(out, z, 1, CD_DIV_IEEE);
        CHECK(st == CD_OK && isinf((double)out[0]), "n=1 IEEE: inverse of 0 is inf, like 1/0");
        st = cd_inv_p(out, z, 1, CD_DIV_PROJECTIVE);
        CHECK(st == CD_OK && isinf((double)out[0]), "n=1 PROJECTIVE: inverse of 0 is inf, like 1/0");
        st = cd_inv_p(out, z, 1, CD_DIV_ERROR);
        CHECK(st == CD_ERR_DIV_ZERO, "n=1 ERROR: inverse of 0 reports CD_ERR_DIV_ZERO");
    }
}

int main(void)
{
    printf("Scalar type: %s | max dim: %d\n\n",
           sizeof(cd_real) == 4 ? "float" : "double", CD_MAX_DIM);

    test_solve_and_inv();
    test_eigen_sym();
    test_qr_and_lstsq();
    test_rotations_and_exp_log();
    test_cd_inv_and_solve();
    test_robustness();

    printf("\nResult: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}