/*
 * linalg.h - الجبر الخطي المتقدم والدوران الأسّي في N بُعد
 *
 * يغطي بنود الصف الثالث (R3.2 إلى R3.8):
 *   - حل الأنظمة الخطية A*x = b ومقلوب المصفوفة (LU مع التبديل الجزئي)
 *   - القيم والمتجهات الذاتية للمصفوفات المتناظرة (Jacobi)
 *   - تفكيك QR وحل المربعات الصغرى
 *   - مصفوفة الدوران من متجه لآخر، إعادة التعامد، exp/log، والاستيفاء الكروي
 *
 * قواعد الذاكرة: لا تخصيص ديناميكي. الذاكرة المؤقتة الرئيسية (work) يوفرها
 * المستدعي، لكن mat_exp وmat_log_rot وmat_slerp وmat_reorthogonalize تستعمل
 * أيضاً مصفوفات مؤقتة على المكدس حجمها CD_MAX_DIM*CD_MAX_DIM لكل منها (مُقاس):
 *     CD_MAX_DIM = 64 (الافتراضي) : نحو 0.75 MB من المكدس (حد ويندوز الافتراضي 1 MB)
 *     CD_MAX_DIM = 16             : أقل من 64 KB
 * فعرِّف -DCD_MAX_DIM=<أصغر قيمة تكفي> على الأجهزة المحدودة.
 *
 * العتبات نسبية لمقياس المصفوفة، فالمصفوفات الصغيرة والكبيرة تُعامَل بالمثل.
 */
#ifndef CD_LINALG_H
#define CD_LINALG_H

#include "vec.h"

/* أكبر قيمة مطلقة بين count عنصراً: مقياس المصفوفة لعتبات نسبية.
   إذا وُجدت NaN تُعاد NaN لتُرفض المدخلات. */
CD_INLINE cd_real la_max_abs(const cd_real *a, int count)
{
    cd_real m = (cd_real)0;
    for (int i = 0; i < count; i++) {
        cd_real v = cd_abs(a[i]);
        if (!(v == v)) return v;
        if (v > m) m = v;
    }
    return m;
}

/* ---------- R3.2: حل الأنظمة الخطية ومقلوب المصفوفة ---------- */

/*
 * تحل النظام الخطي A * x = b باستخدام التحليل LU مع التبديل الجزئي.
 *   x    : المتجه الناتج بطول n (يسمح بأن يتداخل مع b).
 *   A    : مصفوفة n*n (لا تتغير).
 *   b    : متجه الطرف الأيمن بطول n.
 *   n    : البُعد (1 <= n <= CD_MAX_DIM).
 *   work : ذاكرة مؤقتة بحجم n*n يوفرها المستدعي.
 *
 * تعيد CD_ERR_DEGENERATE إذا كانت المصفوفة منفردة (Singular) أو قريبة جداً من التفرد.
 */
CD_INLINE cd_status mat_solve(cd_real *x, const cd_real *A, const cd_real *b,
                              int n, cd_real *work)
{
    if (n < 1 || n > CD_MAX_DIM) return CD_ERR_DIM;

    cd_real rhs[CD_MAX_DIM];
    for (int i = 0; i < n; i++) rhs[i] = b[i];
    for (int i = 0; i < n * n; i++) work[i] = A[i];

    /* عتبة التفرد نسبية لمقياس المصفوفة (لا مطلقة) */
    cd_real scale = la_max_abs(A, n * n);
    if (!(scale > (cd_real)0)) return CD_ERR_DEGENERATE;      /* صفرية أو NaN */
    cd_real tol = scale * (cd_real)CD_EPS * (cd_real)1e-3;

    /* الحذف الغاوسي مع التبديل الجزئي للصفوف */
    for (int k = 0; k < n; k++) {
        int piv = k;
        cd_real max_val = cd_abs(work[k * n + k]);
        for (int i = k + 1; i < n; i++) {
            cd_real v = cd_abs(work[i * n + k]);
            if (v > max_val) { max_val = v; piv = i; }
        }

        if (max_val <= tol || !(max_val == max_val))
            return CD_ERR_DEGENERATE;

        if (piv != k) {
            for (int j = k; j < n; j++) {
                cd_real t = work[k * n + j];
                work[k * n + j] = work[piv * n + j];
                work[piv * n + j] = t;
            }
            cd_real tb = rhs[k];
            rhs[k] = rhs[piv];
            rhs[piv] = tb;
        }

        cd_real diag = work[k * n + k];
        for (int i = k + 1; i < n; i++) {
            cd_real f = work[i * n + k] / diag;
            work[i * n + k] = (cd_real)0;
            for (int j = k + 1; j < n; j++) {
                work[i * n + j] -= f * work[k * n + j];
            }
            rhs[i] -= f * rhs[k];
        }
    }

    /* التعويض الخلفي (Back-substitution) */
    for (int i = n - 1; i >= 0; i--) {
        cd_real sum = rhs[i];
        for (int j = i + 1; j < n; j++) {
            sum -= work[i * n + j] * rhs[j];
        }
        rhs[i] = sum / work[i * n + i];
    }

    cd_copy(x, rhs, n);
    return CD_OK;
}

/*
 * تحسب مقلوب المصفوفة inv = A^-1 باستخدام التحليل LU مع التبديل الجزئي.
 *   inv  : المصفوفة الناتجة n*n (يسمح بأن تتداخل مع A).
 *   A    : المصفوفة الأصلية n*n.
 *   n    : البُعد (1 <= n <= CD_MAX_DIM).
 *   work : ذاكرة مؤقتة بحجم 2 * n * n يوفرها المستدعي.
 *
 * تعيد CD_ERR_DEGENERATE إذا كانت المصفوفة منفردة.
 */
CD_INLINE cd_status mat_inv(cd_real *inv, const cd_real *A, int n, cd_real *work)
{
    if (n < 1 || n > CD_MAX_DIM) return CD_ERR_DIM;

    cd_real *lu  = work;
    cd_real *rhs = work + n * n;

    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            lu[i * n + j] = A[i * n + j];
            rhs[i * n + j] = (i == j) ? (cd_real)1 : (cd_real)0;
        }
    }

    cd_real scale = la_max_abs(A, n * n);
    if (!(scale > (cd_real)0)) return CD_ERR_DEGENERATE;      /* صفرية أو NaN */
    cd_real tol = scale * (cd_real)CD_EPS * (cd_real)1e-3;

    /* الحذف الغاوسي مع التبديل الجزئي */
    for (int k = 0; k < n; k++) {
        int piv = k;
        cd_real max_val = cd_abs(lu[k * n + k]);
        for (int i = k + 1; i < n; i++) {
            cd_real v = cd_abs(lu[i * n + k]);
            if (v > max_val) { max_val = v; piv = i; }
        }

        if (max_val <= tol || !(max_val == max_val))
            return CD_ERR_DEGENERATE;

        if (piv != k) {
            for (int j = 0; j < n; j++) {
                cd_real t1 = lu[k * n + j];
                lu[k * n + j] = lu[piv * n + j];
                lu[piv * n + j] = t1;

                cd_real t2 = rhs[k * n + j];
                rhs[k * n + j] = rhs[piv * n + j];
                rhs[piv * n + j] = t2;
            }
        }

        cd_real diag = lu[k * n + k];
        for (int i = k + 1; i < n; i++) {
            cd_real f = lu[i * n + k] / diag;
            lu[i * n + k] = (cd_real)0;
            for (int j = k + 1; j < n; j++) {
                lu[i * n + j] -= f * lu[k * n + j];
            }
            for (int j = 0; j < n; j++) {
                rhs[i * n + j] -= f * rhs[k * n + j];
            }
        }
    }

    /* التعويض الخلفي لجميع الأعمدة دفعة واحدة */
    for (int col = 0; col < n; col++) {
        for (int i = n - 1; i >= 0; i--) {
            cd_real sum = rhs[i * n + col];
            for (int j = i + 1; j < n; j++) {
                sum -= lu[i * n + j] * rhs[j * n + col];
            }
            rhs[i * n + col] = sum / lu[i * n + i];
        }
    }

    for (int i = 0; i < n * n; i++) inv[i] = rhs[i];
    return CD_OK;
}

/* ---------- R3.3: القيم والمتجهات الذاتية للمصفوفات المتناظرة (Jacobi) ---------- */

/*
 * تحسب القيم الذاتية (eigvals) والمتجهات الذاتية (eigvecs) لمصفوفة متناظرة A (n*n)
 * باستخدام دورات جاكوبي المتكررة.
 *   eigvals : مصفوفة بطول n تحتوي القيم الذاتية (مرتبة تنازلياً).
 *   eigvecs : مصفوفة n*n تحتوي المتجهات الذاتية كأعمدة (العمود j يقابل eigvals[j]).
 *   A       : المصفوفة المتناظرة الأصلية n*n (لا تتغير).
 *   n       : البُعد (1 <= n <= CD_MAX_DIM).
 *   work    : ذاكرة مؤقتة بحجم n*n يوفرها المستدعي.
 *
 * تعيد CD_ERR_DEGENERATE إذا لم تتقارب الخوارزمية خلال الحد الأقصى للدورات.
 */
CD_INLINE cd_status mat_eigen_sym(cd_real *eigvals, cd_real *eigvecs,
                                  const cd_real *A, int n, cd_real *work)
{
    if (n < 1 || n > CD_MAX_DIM) return CD_ERR_DIM;

    /* تهيئة المصفوفة المؤقتة ومصفوفة المتجهات الذاتية كـ Identity */
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            work[i * n + j] = A[i * n + j];
            eigvecs[i * n + j] = (i == j) ? (cd_real)1 : (cd_real)0;
        }
    }

    if (n == 1) {
        eigvals[0] = work[0];
        return CD_OK;
    }

    /* التقارب نسبي لمقياس المصفوفة: المصفوفات الصغيرة والكبيرة تُعامَل سواء */
    cd_real scale = la_max_abs(A, n * n);
    if (!(scale == scale)) return CD_ERR_DEGENERATE;           /* NaN */
    cd_real conv = scale * (cd_real)CD_REL_EPS;

    int max_sweeps = 100;
    for (int sweep = 0; sweep < max_sweeps; sweep++) {
        cd_real off_diag_sum = (cd_real)0;
        for (int i = 0; i < n; i++) {
            for (int j = i + 1; j < n; j++) {
                off_diag_sum += cd_abs(work[i * n + j]);
            }
        }
        if (off_diag_sum <= conv) break;

        for (int p = 0; p < n; p++) {
            for (int q = p + 1; q < n; q++) {
                cd_real apq = work[p * n + q];
                if (cd_abs(apq) <= conv * (cd_real)1e-3) continue;

                cd_real app = work[p * n + p];
                cd_real aqq = work[q * n + q];
                cd_real theta = ((cd_real)0.5) * (aqq - app) / apq;
                cd_real t;
                if (theta >= (cd_real)0) {
                    t = (cd_real)1 / (theta + (cd_real)sqrt((double)((cd_real)1 + theta * theta)));
                } else {
                    t = (cd_real)-1 / (-theta + (cd_real)sqrt((double)((cd_real)1 + theta * theta)));
                }

                cd_real c = (cd_real)1 / (cd_real)sqrt((double)((cd_real)1 + t * t));
                cd_real s = t * c;

                work[p * n + p] = app - t * apq;
                work[q * n + q] = aqq + t * apq;
                work[p * n + q] = (cd_real)0;
                work[q * n + p] = (cd_real)0;

                for (int r = 0; r < n; r++) {
                    if (r != p && r != q) {
                        cd_real arp = work[r * n + p];
                        cd_real arq = work[r * n + q];
                        work[r * n + p] = c * arp - s * arq;
                        work[p * n + r] = work[r * n + p];
                        work[r * n + q] = s * arp + c * arq;
                        work[q * n + r] = work[r * n + q];
                    }
                    /* تحديث مصفوفة المتجهات الذاتية */
                    cd_real vrp = eigvecs[r * n + p];
                    cd_real vrq = eigvecs[r * n + q];
                    eigvecs[r * n + p] = c * vrp - s * vrq;
                    eigvecs[r * n + q] = s * vrp + c * vrq;
                }
            }
        }
    }

    /* فحص التقارب بعد الخروج (يشمل الدورة الأخيرة، ويرفض NaN) */
    {
        cd_real off = (cd_real)0;
        for (int i = 0; i < n; i++)
            for (int j = i + 1; j < n; j++) off += cd_abs(work[i * n + j]);
        if (!(off <= conv)) return CD_ERR_DEGENERATE;
    }

    for (int i = 0; i < n; i++) eigvals[i] = work[i * n + i];

    /* ترتيب القيم الذاتية تنازلياً مع أعمدة المتجهات المقابلة */
    for (int i = 0; i < n - 1; i++) {
        int max_idx = i;
        for (int j = i + 1; j < n; j++) {
            if (eigvals[j] > eigvals[max_idx]) max_idx = j;
        }
        if (max_idx != i) {
            cd_real tmp_val = eigvals[i];
            eigvals[i] = eigvals[max_idx];
            eigvals[max_idx] = tmp_val;
            for (int r = 0; r < n; r++) {
                cd_real tmp_vec = eigvecs[r * n + i];
                eigvecs[r * n + i] = eigvecs[r * n + max_idx];
                eigvecs[r * n + max_idx] = tmp_vec;
            }
        }
    }

    return CD_OK;
}

/* ---------- R3.4: تفكيك QR وحل المربعات الصغرى ---------- */

/*
 * تفكيك QR لمصفوفة A بأبعاد m * n (حيث m >= n) بطريقة Modified Gram-Schmidt:
 *   A = Q * R
 *   Q : مصفوفة m * n بأعمدة متعامدة طبيعية (Q^T * Q = I_n).
 *   R : مصفوفة مثلثية عليا n * n.
 *   m : عدد الصفوف (1 <= m <= CD_MAX_DIM).
 *   n : عدد الأعمدة (1 <= n <= m).
 *
 * تعيد CD_ERR_DEGENERATE إذا كانت الأعمدة مرتبطة خطياً (رتبة غير كاملة).
 */
CD_INLINE cd_status mat_qr(cd_real *Q, cd_real *R, const cd_real *A, int m, int n)
{
    if (m < 1 || m > CD_MAX_DIM || n < 1 || n > m) return CD_ERR_DIM;

    for (int i = 0; i < m * n; i++) Q[i] = A[i];
    for (int i = 0; i < n * n; i++) R[i] = (cd_real)0;

    for (int j = 0; j < n; j++) {
        /* حساب طول العمود j من Q */
        cd_real norm_sq = (cd_real)0;
        for (int i = 0; i < m; i++) {
            cd_real v = Q[i * n + j];
            norm_sq += v * v;
        }
        cd_real rjj = (cd_real)sqrt((double)norm_sq);
        cd_real col0 = (cd_real)0;                 /* طول العمود الأصلي في A */
        for (int i = 0; i < m; i++) col0 += A[i * n + j] * A[i * n + j];
        col0 = (cd_real)sqrt((double)col0);
        if (!(col0 > (cd_real)0) || !(rjj == rjj) ||
            rjj <= col0 * (cd_real)CD_EPS * (cd_real)1e-3)
            return CD_ERR_DEGENERATE;

        R[j * n + j] = rjj;
        cd_real inv_rjj = (cd_real)1 / rjj;
        for (int i = 0; i < m; i++) {
            Q[i * n + j] *= inv_rjj;
        }

        /* إسقاط وطرح مركبة العمود j من بقية الأعمدة k > j */
        for (int k = j + 1; k < n; k++) {
            cd_real dot = (cd_real)0;
            for (int i = 0; i < m; i++) {
                dot += Q[i * n + j] * Q[i * n + k];
            }
            R[j * n + k] = dot;
            for (int i = 0; i < m; i++) {
                Q[i * n + k] -= dot * Q[i * n + j];
            }
        }
    }

    return CD_OK;
}

/*
 * حل مسألة المربعات الصغرى الخطية min ||A * x - b||_2 لمصفوفة A (m * n, m >= n)
 * باستخدام تفكيك QR:
 *   x    : المتجه الناتج بطول n.
 *   A    : مصفوفة m * n.
 *   b    : متجه الطرف الأيمن بطول m.
 *   work : ذاكرة مؤقتة بحجم (m * n + n * n) يوفرها المستدعي.
 */
CD_INLINE cd_status mat_lstsq(cd_real *x, const cd_real *A, const cd_real *b,
                              int m, int n, cd_real *work)
{
    if (m < 1 || m > CD_MAX_DIM || n < 1 || n > m) return CD_ERR_DIM;

    cd_real *Q = work;
    cd_real *R = work + m * n;

    cd_status st = mat_qr(Q, R, A, m, n);
    if (st != CD_OK) return st;

    /* حساب y = Q^T * b (بطول n) */
    cd_real y[CD_MAX_DIM];
    for (int j = 0; j < n; j++) {
        cd_real sum = (cd_real)0;
        for (int i = 0; i < m; i++) {
            sum += Q[i * n + j] * b[i];
        }
        y[j] = sum;
    }

    /* التعويض الخلفي لحل R * x = y */
    for (int i = n - 1; i >= 0; i--) {
        cd_real sum = y[i];
        for (int j = i + 1; j < n; j++) {
            sum -= R[i * n + j] * y[j];
        }
        y[i] = sum / R[i * n + i];
    }

    cd_copy(x, y, n);
    return CD_OK;
}

/* ---------- R3.6: الدوران من متجه لآخر وإعادة التعامد ---------- */

/*
 * تبني مصفوفة دوران R (n*n) تنقل متجه الوحدة a إلى متجه الوحدة b بأقصر زاوية.
 * تعالج حالة التطابق (a ≈ b -> I) وحالة التعاكس التام (a ≈ -b -> دوران 180 درجة).
 * تعيد CD_ERR_DEGENERATE إذا كان أحد المتجهين صفرياً.
 */
CD_INLINE cd_status mat_rot_from_to(cd_real *R, const cd_real *a, const cd_real *b, int n)
{
    if (n < 1 || n > CD_MAX_DIM) return CD_ERR_DIM;

    cd_real u[CD_MAX_DIM], w[CD_MAX_DIM];
    if (vec_normalize(u, a, n, CD_DIV_ERROR) != CD_OK) return CD_ERR_DEGENERATE;
    if (vec_normalize(w, b, n, CD_DIV_ERROR) != CD_OK) return CD_ERR_DEGENERATE;

    if (n == 1) {
        R[0] = (u[0] * w[0] >= (cd_real)0) ? (cd_real)1 : (cd_real)-1;
        return CD_OK;
    }

    /* cos من الجداء الداخلي، وsin من طول المركبة العمودية v = w - cos*u.
       الصيغة دقيقة حتى للزوايا الصغيرة جداً (لا نستعمل 1 - cos الذي يضيّع الدقة). */
    cd_real cos_t = cd_dot(u, w, n);
    cd_real v[CD_MAX_DIM];
    for (int i = 0; i < n; i++) v[i] = w[i] - cos_t * u[i];
    cd_real sin_t = cd_norm(v, n);
    cd_real tiny = (cd_real)CD_EPS * (cd_real)1e-3;

    if (sin_t <= tiny) {
        if (cos_t > (cd_real)0) {            /* متطابقان */
            mat_identity(R, n);
            return CD_OK;
        }
        /* متعاكسان تماماً (180 درجة): نختار أي محور متعامد مع u */
        int min_idx = 0;
        for (int i = 1; i < n; i++)
            if (cd_abs(u[i]) < cd_abs(u[min_idx])) min_idx = i;
        cd_zero(v, n);
        v[min_idx] = (cd_real)1;
        cd_real d = cd_dot(v, u, n);
        for (int i = 0; i < n; i++) v[i] -= d * u[i];
        vec_normalize(v, v, n, CD_DIV_ERROR);
        return mat_rot_plane(R, n, u, v, (cd_real)3.14159265358979323846);
    }

    /* الحالة العامة: v عمودي على u، ونعيد تعامده مرة ثانية فيبقى الأساس
       متعامداً طبيعياً حتى عندما تكون sin صغيرة */
    cd_real inv = (cd_real)1 / sin_t;
    for (int i = 0; i < n; i++) v[i] *= inv;
    cd_real d2 = cd_dot(v, u, n);
    for (int i = 0; i < n; i++) v[i] -= d2 * u[i];
    vec_normalize(v, v, n, CD_DIV_ERROR);

    cd_real nrm = (cd_real)sqrt((double)(cos_t * cos_t + sin_t * sin_t));
    cos_t /= nrm;
    sin_t /= nrm;
    for (int r = 0; r < n; r++) {
        for (int q = 0; q < n; q++) {
            R[r * n + q] = (r == q ? (cd_real)1 : (cd_real)0)
                         + (cos_t - (cd_real)1) * (u[r] * u[q] + v[r] * v[q])
                         + sin_t * (v[r] * u[q] - u[r] * v[q]);
        }
    }
    return CD_OK;
}

/*
 * تعيد تعامد مصفوفة دوران R (n*n) مع الحفاظ على det(R) = +1
 * عبر غرام-شميدت المعدّل على الأعمدة.
 */
CD_INLINE cd_status mat_reorthogonalize(cd_real *R, int n)
{
    if (n < 1 || n > CD_MAX_DIM) return CD_ERR_DIM;

    for (int j = 0; j < n; j++) {
        for (int k = 0; k < j; k++) {
            cd_real dot = (cd_real)0;
            for (int i = 0; i < n; i++) dot += R[i * n + k] * R[i * n + j];
            for (int i = 0; i < n; i++) R[i * n + j] -= dot * R[i * n + k];
        }
        cd_real norm_sq = (cd_real)0;
        for (int i = 0; i < n; i++) norm_sq += R[i * n + j] * R[i * n + j];
        cd_real norm = (cd_real)sqrt((double)norm_sq);
        if (norm <= (cd_real)CD_EPS * (cd_real)1e-3) return CD_ERR_DEGENERATE;
        cd_real inv_n = (cd_real)1 / norm;
        for (int i = 0; i < n; i++) R[i * n + j] *= inv_n;
    }

    /* التأكد من أن المحدّد +1 (وليس انعكاساً -1) */
    cd_real work[CD_MAX_DIM * CD_MAX_DIM];
    if (mat_det(R, n, work) < (cd_real)0) {
        for (int i = 0; i < n; i++) R[i * n + (n - 1)] = -R[i * n + (n - 1)];
    }
    return CD_OK;
}

/* ---------- R3.7: أسّ المصفوفة exp(A) (Scaling & Squaring + Padé [6/6]) ---------- */

/*
 * تحسب out = exp(A) لمصفوفة مربعة A (n*n).
 * work : ذاكرة مؤقتة بحجم 6 * n * n يوفرها المستدعي.
 */
CD_INLINE cd_status mat_exp(cd_real *out, const cd_real *A, int n, cd_real *work)
{
    if (n < 1 || n > CD_MAX_DIM) return CD_ERR_DIM;

    cd_real *As  = work;
    cd_real *A2  = work + 1 * n * n;
    cd_real *A4  = work + 2 * n * n;
    cd_real *A6  = work + 3 * n * n;
    cd_real *U   = work + 4 * n * n;
    cd_real *V   = work + 5 * n * n;

    /* حساب معيار اللانهاية (Infinity Norm) لتحديد معامل التحجيم s */
    cd_real norm_inf = (cd_real)0;
    for (int i = 0; i < n; i++) {
        cd_real row_sum = (cd_real)0;
        for (int j = 0; j < n; j++) row_sum += cd_abs(A[i * n + j]);
        if (row_sum > norm_inf) norm_inf = row_sum;
    }

    int s = 0;
    cd_real scale = (cd_real)1;
    while (norm_inf * scale > (cd_real)0.5 && s < 40) {
        scale *= (cd_real)0.5;
        s++;
    }

    for (int i = 0; i < n * n; i++) As[i] = A[i] * scale;

    /* قوى المصفوفة الزوجية: A2 = As^2, A4 = As^4, A6 = As^6 */
    mat_mul(A2, As, As, n);
    mat_mul(A4, A2, A2, n);
    mat_mul(A6, A4, A2, n);

    /* معاملات بادي [6/6] */
    const cd_real b0 = (cd_real)1.0;
    const cd_real b1 = (cd_real)0.5;
    const cd_real b2 = (cd_real)(5.0 / 44.0);
    const cd_real b3 = (cd_real)(1.0 / 66.0);
    const cd_real b4 = (cd_real)(1.0 / 792.0);
    const cd_real b5 = (cd_real)(1.0 / 15840.0);
    const cd_real b6 = (cd_real)(1.0 / 665280.0);

    /* حساب البسط والمقام: U = As * (b1*I + b3*A2 + b5*A4), V = b0*I + b2*A2 + b4*A4 + b6*A6 */
    cd_real tmp[CD_MAX_DIM * CD_MAX_DIM];
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            int idx = i * n + j;
            cd_real id = (i == j) ? (cd_real)1 : (cd_real)0;
            tmp[idx] = b1 * id + b3 * A2[idx] + b5 * A4[idx];
            V[idx]   = b0 * id + b2 * A2[idx] + b4 * A4[idx] + b6 * A6[idx];
        }
    }
    mat_mul(U, As, tmp, n);

    /* P = V + U  و  Q = V - U  ثم نحل Q * out = P */
    cd_real P[CD_MAX_DIM * CD_MAX_DIM], Q[CD_MAX_DIM * CD_MAX_DIM];
    cd_real Q_inv[CD_MAX_DIM * CD_MAX_DIM];
    for (int i = 0; i < n * n; i++) {
        P[i] = V[i] + U[i];
        Q[i] = V[i] - U[i];
    }

    /* نستخدم A2 و A4 كذاكرة عمل مؤقتة بحجم 2*n*n داخل mat_inv */
    cd_status st = mat_inv(Q_inv, Q, n, A2);
    if (st != CD_OK) return st;

    mat_mul(out, Q_inv, P, n);

    /* مرحلة التربيع المتكرر (Squaring s times) */
    for (int k = 0; k < s; k++) {
        mat_mul(tmp, out, out, n);
        for (int i = 0; i < n * n; i++) out[i] = tmp[i];
    }

    return CD_OK;
}

/* ---------- R3.8: لوغاريتم الدوران log(R) والاستيفاء الكروي SLERP ---------- */

/*
 * تحسب اللوغاريتم الرئيسي Omega = log(R) لمصفوفة دوران R في SO(n)
 * باستخدام الجذر التربيعي العكسي للمصفوفات (Inverse Scaling & Squaring)
 * مع تقريب غريغوري/بادي العكسي.
 *   Omega : مصفوفة متخالفة التناظر (n*n) بحيث exp(Omega) = R.
 *
 * حد معلن: عند زاوية دوران π تماماً (قيمة ذاتية -1) اللوغاريتم الرئيسي غير
 * وحيد، فتعيد الدالة CD_ERR_DEGENERATE بدل أن تعيد أحد الاحتمالات عشوائياً.
 * الدقة المقيسة (double): exp(log(R)) = R بخطأ ≲ 1e-9 في 2D..16D لزوايا حتى 3.0 rad
 * (انظر tests/test_linalg.c القسم 6). قياس القرب من I بمعيار فروبينيوس هو ما
 * أعاد الدقة في الأبعاد العالية.
 *   work  : ذاكرة مؤقتة بحجم 6 * n * n يوفرها المستدعي.
 */
CD_INLINE cd_status mat_log_rot(cd_real *Omega, const cd_real *R, int n, cd_real *work)
{
    if (n < 1 || n > CD_MAX_DIM) return CD_ERR_DIM;

    cd_real *X    = work;
    cd_real *Y    = work + 1 * n * n;
    cd_real *Z    = work + 2 * n * n;
    cd_real *tmp  = work + 3 * n * n;
    cd_real *invw = work + 4 * n * n; /* حجم 2*n*n لـ mat_inv */

    for (int i = 0; i < n * n; i++) X[i] = R[i];

    /* الجذر التربيعي المتكرر للمصفوفة (Denman-Beavers iteration) حتى تقترب X من I */
    int k_roots = 0;
    while (k_roots < 24) {
        /* المسافة إلى I بمعيار فروبينيوس. لا نستعمل أكبر عنصر: في الأبعاد العالية
           تتخفف عناصر المصفوفة بنسبة 1/n فيبدو أن X قريبة من I وطيفها ليس كذلك،
           فتُقطع متسلسلة اللوغاريتم قبل أن تتقارب (وُجد خطأ 1e-2 في 16D). */
        cd_real dist_I = (cd_real)0;
        for (int i = 0; i < n; i++) {
            for (int j = 0; j < n; j++) {
                cd_real d = X[i * n + j] - (i == j ? (cd_real)1 : (cd_real)0);
                dist_I += d * d;
            }
        }
        dist_I = (cd_real)sqrt((double)dist_I);
        if (dist_I <= (cd_real)0.25) break;

        for (int i = 0; i < n * n; i++) Y[i] = X[i];
        mat_identity(Z, n);

        cd_real Y_inv[CD_MAX_DIM * CD_MAX_DIM], Z_inv[CD_MAX_DIM * CD_MAX_DIM];
        for (int it = 0; it < 20; it++) {
            if (mat_inv(Y_inv, Y, n, invw) != CD_OK) return CD_ERR_DEGENERATE;
            if (mat_inv(Z_inv, Z, n, invw) != CD_OK) return CD_ERR_DEGENERATE;

            cd_real diff = (cd_real)0;
            for (int i = 0; i < n * n; i++) {
                cd_real y_next = (cd_real)0.5 * (Y[i] + Z_inv[i]);
                cd_real z_next = (cd_real)0.5 * (Z[i] + Y_inv[i]);
                cd_real d = cd_abs(y_next - Y[i]);
                if (d > diff) diff = d;
                Y[i] = y_next;
                Z[i] = z_next;
            }
            if (diff < (cd_real)CD_EPS * (cd_real)10) break;
        }
        for (int i = 0; i < n * n; i++) X[i] = Y[i];
        k_roots++;
    }

    /* الآن X قريبة جداً من I: نحسب log(X) عبر التحويل T = (X - I)(X + I)^-1
       حيث log(X) = 2 * (T + T^3/3 + T^5/5 + T^7/7 + T^9/9 + T^11/11) */
    cd_real XmI[CD_MAX_DIM * CD_MAX_DIM], XpI[CD_MAX_DIM * CD_MAX_DIM];
    cd_real XpI_inv[CD_MAX_DIM * CD_MAX_DIM], T[CD_MAX_DIM * CD_MAX_DIM];
    cd_real T2[CD_MAX_DIM * CD_MAX_DIM], Tpow[CD_MAX_DIM * CD_MAX_DIM];

    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            int idx = i * n + j;
            cd_real id = (i == j) ? (cd_real)1 : (cd_real)0;
            XmI[idx] = X[idx] - id;
            XpI[idx] = X[idx] + id;
        }
    }

    if (mat_inv(XpI_inv, XpI, n, invw) != CD_OK) return CD_ERR_DEGENERATE;
    mat_mul(T, XmI, XpI_inv, n);
    mat_mul(T2, T, T, n);

    for (int i = 0; i < n * n; i++) {
        Omega[i] = T[i];
        Tpow[i]  = T[i];
    }

    for (int term = 3; term <= 11; term += 2) {
        mat_mul(tmp, Tpow, T2, n);
        for (int i = 0; i < n * n; i++) {
            Tpow[i]   = tmp[i];
            Omega[i] += Tpow[i] / (cd_real)term;
        }
    }

    /* الضرب في 2 * 2^k_roots وفرض التخالف التناظري الصافي 0.5*(Omega - Omega^T) */
    cd_real factor = (cd_real)2 * (cd_real)(1 << k_roots);
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            tmp[i * n + j] = factor * Omega[i * n + j];
        }
    }
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            Omega[i * n + j] = (cd_real)0.5 * (tmp[i * n + j] - tmp[j * n + i]);
        }
    }

    return CD_OK;
}

/*
 * الاستيفاء الكروي بين مصفوفتي دوران R0 و R1 في SO(n) عند المعامل t في [0, 1]:
 *   R(t) = R0 * exp(t * log(R0^T * R1))
 *   work : ذاكرة مؤقتة بحجم 8 * n * n يوفرها المستدعي.
 */
CD_INLINE cd_status mat_slerp(cd_real *out, const cd_real *R0, const cd_real *R1,
                              cd_real t, int n, cd_real *work)
{
    if (n < 1 || n > CD_MAX_DIM) return CD_ERR_DIM;

    cd_real *R0T   = work;
    cd_real *Rrel  = work + 1 * n * n;
    cd_real *sub_w = work + 2 * n * n; /* حجم 6*n*n */

    cd_real Omega[CD_MAX_DIM * CD_MAX_DIM], Rstep[CD_MAX_DIM * CD_MAX_DIM];

    mat_transpose(R0T, R0, n);
    mat_mul(Rrel, R0T, R1, n);

    cd_status st = mat_log_rot(Omega, Rrel, n, sub_w);
    if (st != CD_OK) return st;

    for (int i = 0; i < n * n; i++) Omega[i] *= t;

    st = mat_exp(Rstep, Omega, n, sub_w);
    if (st != CD_OK) return st;

    mat_mul(out, R0, Rstep, n);
    return CD_OK;
}

/* ---------- R3.8 (تتمة): استيفاء المتجهات ---------- */

/*
 * nlerp: استيفاء خطي ثم تطبيع. أرخص من slerp لكن سرعته الزاوية غير ثابتة.
 * يعيد CD_ERR_DEGENERATE إذا كان الناتج صفرياً (مثلاً a = -b عند t = 0.5).
 */
CD_INLINE cd_status vec_nlerp(cd_real *out, const cd_real *a, const cd_real *b,
                              cd_real t, int n)
{
    if (n < 1 || n > CD_MAX_DIM) return CD_ERR_DIM;
    cd_real tmp[CD_MAX_DIM];
    for (int i = 0; i < n; i++) tmp[i] = ((cd_real)1 - t) * a[i] + t * b[i];
    if (vec_normalize(out, tmp, n, CD_DIV_ERROR) != CD_OK) return CD_ERR_DEGENERATE;
    return CD_OK;
}

/*
 * slerp: استيفاء على الدائرة العظمى بين اتجاهي a وb بسرعة زاوية ثابتة.
 *   out(t) = cos(t*w) u + sin(t*w) v ، حيث w الزاوية بين الاتجاهين و v العمودي.
 * المدخلان يُطبَّعان، والناتج متجه وحدة. t خارج [0,1] يستكمل على الدائرة نفسها.
 * تعيد CD_ERR_DEGENERATE إذا كان أحدهما صفرياً أو كانا متعاكسين تماماً
 * (الدائرة العظمى غير وحيدة).
 */
CD_INLINE cd_status vec_slerp(cd_real *out, const cd_real *a, const cd_real *b,
                              cd_real t, int n)
{
    if (n < 1 || n > CD_MAX_DIM) return CD_ERR_DIM;
    cd_real u[CD_MAX_DIM], w[CD_MAX_DIM], v[CD_MAX_DIM];
    if (vec_normalize(u, a, n, CD_DIV_ERROR) != CD_OK) return CD_ERR_DEGENERATE;
    if (vec_normalize(w, b, n, CD_DIV_ERROR) != CD_OK) return CD_ERR_DEGENERATE;

    cd_real c = cd_dot(u, w, n);
    for (int i = 0; i < n; i++) v[i] = w[i] - c * u[i];
    cd_real s = cd_norm(v, n);                 /* = sin(w) لأن u وw وحدتان */
    cd_real tiny = (cd_real)CD_EPS * (cd_real)1e-3;

    if (s <= tiny) {
        if (c > (cd_real)0) { cd_copy(out, u, n); return CD_OK; }   /* متطابقان */
        return CD_ERR_DEGENERATE;                                    /* متعاكسان */
    }
    cd_real omega = (cd_real)atan2((double)s, (double)c);
    cd_real ct = (cd_real)cos((double)(t * omega));
    cd_real st = (cd_real)sin((double)(t * omega)) / s;
    for (int i = 0; i < n; i++) out[i] = ct * u[i] + st * v[i];
    return CD_OK;
}

/* ---------- R1.7: حل معادلة كايلي-ديكسون اليسارية a * x = b ---------- */

/*
 * تحل المعادلة الجبرية a * x = b في أي بُعد n (حتى 16D وما فوق)
 * بتحويلها إلى النظام الخطي L_a * x = b عبر مصفوفة الضرب اليساري cd_left_matrix.
 *   x    : الحل الناتج بطول n (يسمح بأن يتداخل مع a أو b).
 *   a    : المعامل الأيسر بطول n.
 *   b    : الطرف الأيمن بطول n.
 *   n    : البُعد (قوة للعدد 2، 1 <= n <= CD_MAX_DIM).
 *   work : ذاكرة مؤقتة بحجم 2 * n * n يوفرها المستدعي.
 *
 * ملاحظة هندسية: في n >= 16، إذا كان a قاسم صفر (Zero Divisor) فإن مصفوفته
 * L_a تكون منفردة، فتعيد الدالة CD_ERR_DEGENERATE تلقائياً.
 */
CD_INLINE cd_status cd_solve_left(cd_real *x, const cd_real *a, const cd_real *b,
                                  int n, cd_real *work)
{
    if (!cd_valid_dim(n)) return CD_ERR_DIM;

    cd_real *La     = work;
    cd_real *lu_wrk = work + n * n;

    cd_left_matrix(La, a, n);
    return mat_solve(x, La, b, n, lu_wrk);
}

#endif /* CD_LINALG_H */