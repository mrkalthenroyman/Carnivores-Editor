/*
 * fixed_tpl.h - قالب العمليات لصيغة ثابتة الفاصلة واحدة
 *
 * لا حارس تضمين عمداً: يُضمَّن من fixed.h مرتين بتعريف الماكروات:
 *     FXT_P     بادئة العمليات العددية      (fx16)
 *     FXT_PCD   بادئة عمليات جبر كايلي-ديكسون (fx16cd)
 *     FXT_T     نوع التخزين                  (int32_t)
 *     FXT_FRAC  عدد بتّات الكسر              (16)
 *     FXT_MAX   أكبر قيمة خام (النطاق متناظر) (INT32_MAX)
 *
 * كل عملية قد تُشبِّع تأخذ sat (مؤشر عدّاد اختياري). المصفوفات من النوع FXT_T.
 */

#define FXT_CAT_(a, b) a##b
#define FXT_CAT(a, b)  FXT_CAT_(a, b)
#define FXT_S(name)    FXT_CAT(FXT_P, name)
#define FXT_A(name)    FXT_CAT(FXT_PCD, name)

/* ---------- عددي ---------- */

CD_INLINE FXT_T FXT_S(_one)(void) { return (FXT_T)(((int64_t)1) << FXT_FRAC); }
CD_INLINE FXT_T FXT_S(_max)(void) { return (FXT_T)FXT_MAX; }

CD_INLINE FXT_T FXT_S(_add)(FXT_T a, FXT_T b, int *sat)
{
    return (FXT_T)fx_clamp_i128(fx_i128_add(fx_i128_from_i64(a), fx_i128_from_i64(b)),
                                FXT_MAX, sat);
}
CD_INLINE FXT_T FXT_S(_neg)(FXT_T a) { return (FXT_T)fx_neg_raw(a, FXT_MAX); }
CD_INLINE FXT_T FXT_S(_sub)(FXT_T a, FXT_T b, int *sat)
{
    return (FXT_T)fx_clamp_i128(
        fx_i128_add(fx_i128_from_i64(a), fx_i128_from_i64(fx_neg_raw(b, FXT_MAX))),
        FXT_MAX, sat);
}
CD_INLINE FXT_T FXT_S(_abs)(FXT_T a) { return (a < 0) ? FXT_S(_neg)(a) : a; }

CD_INLINE FXT_T FXT_S(_mul)(FXT_T a, FXT_T b, int *sat)
{
    return (FXT_T)fx_round_shift_sat(fx_mul_i64(a, b), FXT_FRAC, FXT_MAX, sat);
}

/* a / b : تعيد CD_ERR_DIV_ZERO (والناتج 0) إذا كان b = 0 */
CD_INLINE cd_status FXT_S(_div)(FXT_T *out, FXT_T a, FXT_T b, int *sat)
{
    int na = (a < 0), nb = (b < 0);
    fx_u128 n, d;
    if (b == 0) { *out = 0; return CD_ERR_DIV_ZERO; }
    n.hi = 0; n.lo = na ? (uint64_t)0 - (uint64_t)(int64_t)a : (uint64_t)(int64_t)a;
    d.hi = 0; d.lo = nb ? (uint64_t)0 - (uint64_t)(int64_t)b : (uint64_t)(int64_t)b;
    n = fx_u128_shl(n, FXT_FRAC);
    *out = (FXT_T)fx_mag_to_raw(fx_div_round_u128(n, d), na != nb, FXT_MAX, sat);
    return CD_OK;
}

/* sqrt(a) مقرَّباً إلى الأقرب. a < 0: CD_ERR_INDETERMINATE والناتج 0 */
CD_INLINE cd_status FXT_S(_sqrt)(FXT_T *out, FXT_T a, int *sat)
{
    fx_u128 n;
    uint64_t r;
    fx_u128 m;
    if (a < 0) { *out = 0; return CD_ERR_INDETERMINATE; }
    n.hi = 0; n.lo = (uint64_t)(int64_t)a;
    n = fx_u128_shl(n, FXT_FRAC);              /* sqrt(a_raw * 2^f) = sqrt(a) * 2^f */
    r = fx_isqrt_round_u128(n);
    m.hi = 0; m.lo = r;
    *out = (FXT_T)fx_mag_to_raw(m, 0, FXT_MAX, sat);
    return CD_OK;
}

#ifndef FX_NO_FLOAT
/* تحويل من/إلى double (للاختبار والراحة فقط؛ لا تُستعمل على أجهزة بلا وحدة عشرية) */
CD_INLINE FXT_T FXT_S(_from_double)(double d, int *sat)
{
    double s = d * (double)((uint64_t)1 << FXT_FRAC);
    int neg = (s < 0);
    double m = neg ? -s : s;
    uint64_t r;
    if (!(s == s)) { if (sat) (*sat)++; return 0; }               /* NaN */
    if (m >= 9223372036854775808.0) { if (sat) (*sat)++; return (FXT_T)(neg ? -FXT_MAX : FXT_MAX); }
    r = (uint64_t)(m + 0.5);                                      /* تقريب بعيداً عن الصفر */
    if (r > (uint64_t)FXT_MAX) { if (sat) (*sat)++; r = (uint64_t)FXT_MAX; }
    return neg ? (FXT_T)(-(int64_t)r) : (FXT_T)r;
}
CD_INLINE double FXT_S(_to_double)(FXT_T a)
{
    return (double)a / (double)((uint64_t)1 << FXT_FRAC);
}
#endif

/* ---------- جبر كايلي-ديكسون (n = قوة للعدد 2) ---------- */

CD_INLINE void FXT_A(_zero)(FXT_T *o, int n) { for (int i = 0; i < n; i++) o[i] = 0; }
CD_INLINE void FXT_A(_copy)(FXT_T *o, const FXT_T *x, int n) { for (int i = 0; i < n; i++) o[i] = x[i]; }
CD_INLINE void FXT_A(_one)(FXT_T *o, int n) { FXT_A(_zero)(o, n); o[0] = FXT_S(_one)(); }
CD_INLINE void FXT_A(_basis)(FXT_T *o, int n, int k) { FXT_A(_zero)(o, n); o[k] = FXT_S(_one)(); }

CD_INLINE void FXT_A(_add)(FXT_T *o, const FXT_T *x, const FXT_T *y, int n, int *sat)
{
    for (int i = 0; i < n; i++) o[i] = FXT_S(_add)(x[i], y[i], sat);
}
CD_INLINE void FXT_A(_sub)(FXT_T *o, const FXT_T *x, const FXT_T *y, int n, int *sat)
{
    for (int i = 0; i < n; i++) o[i] = FXT_S(_sub)(x[i], y[i], sat);
}
CD_INLINE void FXT_A(_neg)(FXT_T *o, const FXT_T *x, int n)
{
    for (int i = 0; i < n; i++) o[i] = FXT_S(_neg)(x[i]);
}
/* المرافق: يُبقي المركّب الحقيقي ويعكس الباقي */
CD_INLINE void FXT_A(_conj)(FXT_T *o, const FXT_T *x, int n)
{
    FXT_T r0 = x[0];
    for (int i = 1; i < n; i++) o[i] = FXT_S(_neg)(x[i]);
    o[0] = r0;
}
CD_INLINE void FXT_A(_scale)(FXT_T *o, const FXT_T *x, FXT_T s, int n, int *sat)
{
    for (int i = 0; i < n; i++) o[i] = FXT_S(_mul)(x[i], s, sat);
}

/* sum x_i y_i : مراكمة بدقة كاملة وتقريب واحد */
CD_INLINE FXT_T FXT_A(_dot)(const FXT_T *x, const FXT_T *y, int n, int *sat)
{
    fx_i128 acc;
    acc.lo = 0; acc.hi = 0;
    for (int i = 0; i < n; i++) acc = fx_i128_add_sat(acc, fx_mul_i64(x[i], y[i]));
    return (FXT_T)fx_round_shift_sat(acc, FXT_FRAC, FXT_MAX, sat);
}
CD_INLINE FXT_T FXT_A(_norm2)(const FXT_T *x, int n, int *sat) { return FXT_A(_dot)(x, x, n, sat); }

/* |x| = sqrt(sum x_i^2) : الجذر من المجموع الدقيق مباشرة (بلا تقريب مزدوج) */
CD_INLINE FXT_T FXT_A(_norm)(const FXT_T *x, int n, int *sat)
{
    fx_i128 acc;
    fx_u128 s, m;
    acc.lo = 0; acc.hi = 0;
    for (int i = 0; i < n; i++) acc = fx_i128_add_sat(acc, fx_mul_i64(x[i], x[i]));
    s.hi = (uint64_t)acc.hi; s.lo = acc.lo;
    m.hi = 0; m.lo = fx_isqrt_round_u128(s);
    return (FXT_T)fx_mag_to_raw(m, 0, FXT_MAX, sat);
}

/*
 * out = x * y عبر جدول الإشارات tbl (من cd_sign_table). كل مركّب ناتج هو مجموع
 * n حداً يُراكَم بدقة كاملة ثم يُقرَّب مرة واحدة. يسمح بتداخل out مع المدخلات.
 * يعيد CD_ERR_DIM لبُعد غير صالح.
 */
CD_INLINE cd_status FXT_A(_mul)(FXT_T *out, const FXT_T *x, const FXT_T *y, int n,
                                const signed char *tbl, int *sat)
{
    FXT_T res[CD_MAX_DIM];
    if (!cd_valid_dim(n)) return CD_ERR_DIM;
    for (int k = 0; k < n; k++) {
        fx_i128 acc;
        acc.lo = 0; acc.hi = 0;
        for (int i = 0; i < n; i++) {
            int j = i ^ k;
            fx_i128 t = fx_mul_i64(x[i], y[j]);
            acc = fx_i128_add_sat(acc, (tbl[i * n + j] > 0) ? t : fx_i128_neg(t));
        }
        res[k] = (FXT_T)fx_round_shift_sat(acc, FXT_FRAC, FXT_MAX, sat);
    }
    for (int k = 0; k < n; k++) out[k] = res[k];
    return CD_OK;
}

/*
 * x^-1 = conj(x) / |x|^2 بدقة كاملة: كل مركّب = conj_i * 2^(2f) / S حيث S المجموع
 * الدقيق لمربعات المركّبات، فيُقرَّب مرة واحدة. الصفر: CD_ERR_DIV_ZERO (والناتج 0).
 * (في الجبر بلا قواسم صفر لعنصر غير صفري. وفي 16D كل عنصر غير صفري له مقلوب أيضاً.)
 */
CD_INLINE cd_status FXT_A(_inv)(FXT_T *out, const FXT_T *x, int n, int *sat)
{
    FXT_T res[CD_MAX_DIM];
    fx_i128 acc;
    fx_u128 s;
    if (!cd_valid_dim(n)) return CD_ERR_DIM;
    acc.lo = 0; acc.hi = 0;
    for (int i = 0; i < n; i++) acc = fx_i128_add_sat(acc, fx_mul_i64(x[i], x[i]));
    if (acc.hi == 0 && acc.lo == 0) { FXT_A(_zero)(out, n); return CD_ERR_DIV_ZERO; }
    s.hi = (uint64_t)acc.hi; s.lo = acc.lo;
    for (int i = 0; i < n; i++) {
        int64_t c = (i == 0) ? (int64_t)x[0] : fx_neg_raw(x[i], FXT_MAX);
        int neg = (c < 0);
        fx_u128 num;
        num.hi = 0; num.lo = neg ? (uint64_t)0 - (uint64_t)c : (uint64_t)c;
        num = fx_u128_shl(num, 2 * FXT_FRAC);
        res[i] = (FXT_T)fx_mag_to_raw(fx_div_round_u128(num, s), neg, FXT_MAX, sat);
    }
    for (int i = 0; i < n; i++) out[i] = res[i];
    return CD_OK;
}

/*
 * مصفوفة الضرب من اليسار: M * y = x * y ، حيث M[k][j] = s(k^j, j) * x[k^j].
 * دقيقة تماماً (لا حساب، مجرد تبديل وإشارات). M بحجم n*n بترتيب الصفوف.
 */
CD_INLINE cd_status FXT_A(_left_matrix)(FXT_T *M, const FXT_T *x, int n, const signed char *tbl)
{
    if (!cd_valid_dim(n)) return CD_ERR_DIM;
    for (int k = 0; k < n; k++)
        for (int j = 0; j < n; j++) {
            int i = k ^ j;
            M[k * n + j] = (tbl[i * n + j] > 0) ? x[i] : (FXT_T)fx_neg_raw(x[i], FXT_MAX);
        }
    return CD_OK;
}

/* ---------- مصفوفات عامة n*n (أي n <= CD_MAX_DIM) ---------- */

/* out = M x : كل مركّب مراكمة دقيقة وتقريب واحد. يسمح بتداخل out مع x. */
CD_INLINE cd_status FXT_A(_mat_vec)(FXT_T *out, const FXT_T *M, const FXT_T *x, int n, int *sat)
{
    FXT_T res[CD_MAX_DIM];
    if (n < 1 || n > CD_MAX_DIM) return CD_ERR_DIM;
    for (int i = 0; i < n; i++) {
        fx_i128 acc;
        acc.lo = 0; acc.hi = 0;
        for (int j = 0; j < n; j++) acc = fx_i128_add_sat(acc, fx_mul_i64(M[i * n + j], x[j]));
        res[i] = (FXT_T)fx_round_shift_sat(acc, FXT_FRAC, FXT_MAX, sat);
    }
    for (int i = 0; i < n; i++) out[i] = res[i];
    return CD_OK;
}

/* out = A B (out لا يتداخل مع A أو B) */
CD_INLINE cd_status FXT_A(_mat_mul)(FXT_T *out, const FXT_T *A, const FXT_T *B, int n, int *sat)
{
    if (n < 1 || n > CD_MAX_DIM) return CD_ERR_DIM;
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++) {
            fx_i128 acc;
            acc.lo = 0; acc.hi = 0;
            for (int k = 0; k < n; k++) acc = fx_i128_add_sat(acc, fx_mul_i64(A[i * n + k], B[k * n + j]));
            out[i * n + j] = (FXT_T)fx_round_shift_sat(acc, FXT_FRAC, FXT_MAX, sat);
        }
    return CD_OK;
}

#ifndef FX_NO_FLOAT
CD_INLINE void FXT_A(_from_double)(FXT_T *o, const double *x, int n, int *sat)
{
    for (int i = 0; i < n; i++) o[i] = FXT_S(_from_double)(x[i], sat);
}
CD_INLINE void FXT_A(_to_double)(double *o, const FXT_T *x, int n)
{
    for (int i = 0; i < n; i++) o[i] = FXT_S(_to_double)(x[i]);
}
#endif

#undef FXT_CAT_
#undef FXT_CAT
#undef FXT_S
#undef FXT_A
