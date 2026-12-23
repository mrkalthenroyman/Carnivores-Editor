/*
 * vec.h - متجهات ومصفوفات N-بُعدية ودوران في أي مستوى
 *
 * المتجه: مصفوفة من n عدداً (cd_real).  المصفوفة: n*n بترتيب الصفوف.
 * هنا n لا يلزم أن يكون قوة للعدد 2 (المتجهات في 3D أو 5D مسموحة)،
 * فقط n <= CD_MAX_DIM.  (قيد القوة للعدد 2 خاص بـ cd_mul وجبر كايلي-ديكسون.)
 *
 * عمليات المتجهات الجاهزة من cd.h (تعمل على أي n):
 *     cd_add  cd_sub  cd_neg  cd_scale  cd_dot  cd_norm  cd_norm2  cd_copy  cd_zero
 *
 * قواعد الذاكرة: لا تخصيص ديناميكي. الدوال التي تحتاج ذاكرة مؤقتة كبيرة
 * (مثل mat_det) تطلبها من المستدعي صراحةً. وmat_mul وmat_transpose
 * تتطلبان ألا يتداخل المخرج مع المدخلات.
 *
 * مستويات الدوران: في N بُعد يوجد N(N-1)/2 مستوى دوران مستقل
 * (في 16D: 120).  الدوران في مستوى (i, j) بزاوية t يحوّل e_i نحو e_j.
 */
#ifndef CD_VEC_H
#define CD_VEC_H

#include "policy.h"

CD_INLINE cd_real cd_abs(cd_real x) { return x < (cd_real)0 ? -x : x; }

/* ---------- متجهات ---------- */

/* x / |x| حسب سياسة القسمة (المتجه الصفري يعالجه الوضع المختار) */
CD_INLINE cd_status vec_normalize(cd_real *out, const cd_real *x, int n,
                                  cd_div_policy p)
{
    cd_real len = cd_norm(x, n);
    cd_real tmp[CD_MAX_DIM];
    cd_status st = CD_OK, s;
    for (int i = 0; i < n; i++) {
        tmp[i] = cd_rdiv(x[i], len, p, &s);
        if (st == CD_OK) st = s;
    }
    cd_copy(out, tmp, n);
    return st;
}

/*
 * أساس متعامد طبيعي لمستوى يمتد على a وb (Gram-Schmidt).
 * u وv يجب ألا يتداخلا مع a وb.
 * يعيد CD_ERR_DEGENERATE إذا كان a صفرياً أو b موازياً لـ a.
 */
CD_INLINE cd_status vec_plane_basis(cd_real *u, cd_real *v,
                                    const cd_real *a, const cd_real *b, int n)
{
    cd_real na = cd_norm(a, n);
    if (na < (cd_real)CD_EPS) return CD_ERR_DEGENERATE;
    cd_scale(u, a, (cd_real)1 / na, n);

    cd_real d = cd_dot(b, u, n);
    for (int i = 0; i < n; i++) v[i] = b[i] - d * u[i];

    cd_real nv = cd_norm(v, n);
    if (nv < (cd_real)CD_EPS) return CD_ERR_DEGENERATE;
    cd_scale(v, v, (cd_real)1 / nv, n);
    return CD_OK;
}

/* ---------- مصفوفات ---------- */

CD_INLINE void mat_identity(cd_real *M, int n)
{
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++)
            M[i * n + j] = (i == j) ? (cd_real)1 : (cd_real)0;
}

/* out = A * B   (out لا يتداخل مع A أو B) */
CD_INLINE void mat_mul(cd_real *out, const cd_real *A, const cd_real *B, int n)
{
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++) {
            cd_real s = (cd_real)0;
            for (int k = 0; k < n; k++) s += A[i * n + k] * B[k * n + j];
            out[i * n + j] = s;
        }
}

/* out = M * x   (يسمح بأن يكون out هو x) */
CD_INLINE void mat_vec(cd_real *out, const cd_real *M, const cd_real *x, int n)
{
    cd_real tmp[CD_MAX_DIM];
    for (int i = 0; i < n; i++) {
        cd_real s = (cd_real)0;
        for (int j = 0; j < n; j++) s += M[i * n + j] * x[j];
        tmp[i] = s;
    }
    cd_copy(out, tmp, n);
}

/* out = M^T   (out لا يتداخل مع M) */
CD_INLINE void mat_transpose(cd_real *out, const cd_real *M, int n)
{
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++) out[j * n + i] = M[i * n + j];
}

/*
 * المحدّد بالتحليل LU مع التبديل الجزئي. work: ذاكرة n*n يوفرها المستدعي
 * (تُتلف محتواها). M لا يتغير.
 */
CD_INLINE cd_real mat_det(const cd_real *M, int n, cd_real *work)
{
    for (int i = 0; i < n * n; i++) work[i] = M[i];
    cd_real det = (cd_real)1;
    for (int k = 0; k < n; k++) {
        int piv = k;
        for (int i = k + 1; i < n; i++)
            if (cd_abs(work[i * n + k]) > cd_abs(work[piv * n + k])) piv = i;
        if (work[piv * n + k] == (cd_real)0) return (cd_real)0;
        if (piv != k) {
            for (int j = 0; j < n; j++) {
                cd_real t = work[k * n + j];
                work[k * n + j] = work[piv * n + j];
                work[piv * n + j] = t;
            }
            det = -det;
        }
        det *= work[k * n + k];
        for (int i = k + 1; i < n; i++) {
            cd_real f = work[i * n + k] / work[k * n + k];
            for (int j = k + 1; j < n; j++)
                work[i * n + j] -= f * work[k * n + j];
        }
    }
    return det;
}

/* أكبر انحراف لـ M^T M عن المصفوفة الوحدة (صفر = متعامدة تماماً) */
CD_INLINE double mat_orthogonality_error(const cd_real *M, int n)
{
    double worst = 0;
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++) {
            double s = 0;
            for (int k = 0; k < n; k++)
                s += (double)M[k * n + i] * (double)M[k * n + j];
            if (i == j) s -= 1.0;
            if (s < 0) s = -s;
            if (s > worst) worst = s;
        }
    return worst;
}

/* ---------- الدوران ---------- */

/* عدد مستويات الدوران المستقلة في n بُعد */
CD_INLINE int cd_plane_count(int n) { return n * (n - 1) / 2; }

/* يحوّل رقم المستوى k (0 .. count-1) إلى زوج المحورين (i < j). 0 إن كان k خارج النطاق */
CD_INLINE int cd_plane_axes(int n, int k, int *i, int *j)
{
    if (k < 0 || k >= cd_plane_count(n)) return 0;
    for (int a = 0; a < n - 1; a++) {
        int row = n - 1 - a;
        if (k < row) { *i = a; *j = a + 1 + k; return 1; }
        k -= row;
    }
    return 0;
}

/* دوران بزاوية theta في مستوى المحورين (i, j): e_i ← cos·e_i + sin·e_j */
CD_INLINE void mat_rot_axes(cd_real *M, int n, int i, int j, cd_real theta)
{
    cd_real c = (cd_real)cos((double)theta);
    cd_real s = (cd_real)sin((double)theta);
    mat_identity(M, n);
    M[i * n + i] = c;  M[i * n + j] = -s;
    M[j * n + i] = s;  M[j * n + j] = c;
}

/*
 * دوران بزاوية theta في المستوى الذي يمتد على u وv (متعامدان طبيعيان):
 *     R = I + (cos-1)(u u^T + v v^T) + sin (v u^T - u v^T)
 * يحوّل u نحو v.  يعيد CD_ERR_NOT_ORTHONORMAL إذا لم يتحقق التعامد.
 */
CD_INLINE cd_status mat_rot_plane(cd_real *M, int n, const cd_real *u,
                                  const cd_real *v, cd_real theta)
{
    if (cd_abs(cd_dot(u, u, n) - (cd_real)1) > (cd_real)CD_EPS * 1000 ||
        cd_abs(cd_dot(v, v, n) - (cd_real)1) > (cd_real)CD_EPS * 1000 ||
        cd_abs(cd_dot(u, v, n))              > (cd_real)CD_EPS * 1000)
        return CD_ERR_NOT_ORTHONORMAL;

    cd_real c = (cd_real)cos((double)theta);
    cd_real s = (cd_real)sin((double)theta);
    for (int r = 0; r < n; r++)
        for (int q = 0; q < n; q++) {
            M[r * n + q] = (r == q ? (cd_real)1 : (cd_real)0)
                         + (c - (cd_real)1) * (u[r] * u[q] + v[r] * v[q])
                         + s * (v[r] * u[q] - u[r] * v[q]);
        }
    return CD_OK;
}

#endif /* CD_VEC_H */