/*
 * fixed.h - حساب ثابت الفاصلة (بلا أي عملية عشرية) لجبر كايلي-ديكسون
 *
 * صيغتان (قرار D3 في docs/MATH_SPEC.md):
 *
 *   fx16 : Q16.16 على int32 .  الدقة 2^-16 ≈ 1.5e-5 ، المدى ±32768
 *   fx32 : Q32.32 على int64 .  الدقة 2^-32 ≈ 2.3e-10، المدى ±2147483648
 *   (للمقارنة: double دقته ≈ 1.1e-16. لا ثابت فاصلة يطابقه.)
 *
 * المبادئ:
 *   - الدقة أولاً: الجداء والجمع المتراكم يُحسبان بدقة كاملة في عدد صحيح 128 بتاً
 *     **ثم يُقرَّب مرة واحدة** (لا مرة لكل حد)، فخطأ كل ناتج ≤ نصف وحدة أخيرة
 *     بالنسبة لمدخلاته المكمّاة.
 *   - **تشبّع لا التفاف**: الفيض يثبّت الناتج عند ±الحد الأقصى ويزيد عداد sat.
 *     المدى متناظر [-max, +max]، فلا تنتج أبداً أصغر قيمة سالبة، والنفي دالة تامة.
 *   - التقريب: إلى الأقرب والتعادل بعيداً عن الصفر، فهو **دالة فردية**:
 *     (-x)(-y) = xy و x(-y) = -(xy) تامتان بالبت.
 *   - الجداء عبر جدول الإشارات (cdtab.h): e_i e_j = ± e_(i XOR j)، فلا يحتاج
 *     إلا جمعاً وضرباً صحيحين، وناتج قواسم الصفر يكون صفراً تماماً.
 *   - لا يستعمل هذا الملف float أو double (يُتحقق بـ -mgeneral-regs-only)، عدا
 *     دالتي التحويل from_double/to_double، وتُحذفان بتعريف FX_NO_FLOAT.
 *
 * sat: مؤشر عدّاد اختياري (قد يكون NULL) يزداد مرة لكل ناتج شُبِّع.
 *
 * حد معلن: __int128 غير معياري فلا نستعمله. التنفيذ المحمول هنا أبطأ منه
 * (القسمة والجذر بخوارزميات خانة-خانة)، وهو مناسب للدقة لا للسرعة القصوى.
 */
#ifndef CD_FIXED_H
#define CD_FIXED_H

#include <stdint.h>
#include "cdtab.h"
#include "status.h"

/* ====================================================================
 * عدد صحيح 128 بتاً محمول
 * ==================================================================== */

typedef struct { uint64_t lo; int64_t hi; } fx_i128;      /* مكمّل الاثنين */
typedef struct { uint64_t hi, lo; } fx_u128;              /* بلا إشارة      */

CD_INLINE fx_i128 fx_i128_from_i64(int64_t v)
{
    fx_i128 r;
    r.lo = (uint64_t)v;
    r.hi = (v < 0) ? -1 : 0;
    return r;
}

CD_INLINE fx_i128 fx_i128_add(fx_i128 a, fx_i128 b)
{
    fx_i128 r;
    r.lo = a.lo + b.lo;
    r.hi = (int64_t)((uint64_t)a.hi + (uint64_t)b.hi + (uint64_t)(r.lo < a.lo));
    return r;
}

CD_INLINE fx_i128 fx_i128_neg(fx_i128 a)
{
    fx_i128 r;
    r.lo = ~a.lo + 1;
    r.hi = (int64_t)(~(uint64_t)a.hi + (uint64_t)(r.lo == 0));
    return r;
}

/* جمع بتشبّع عند ±(2^127 - 1): يمنع التفاف المراكم */
CD_INLINE fx_i128 fx_i128_add_sat(fx_i128 a, fx_i128 b)
{
    fx_i128 r = fx_i128_add(a, b);
    int sa = (a.hi < 0), sb = (b.hi < 0), sr = (r.hi < 0);
    if (sa == sb && sr != sa) {
        fx_i128 mx;
        mx.lo = UINT64_MAX; mx.hi = INT64_MAX;
        r = sa ? fx_i128_neg(mx) : mx;
    }
    return r;
}

/* جداء 64×64 -> 128 بلا إشارة (بأجزاء 32 بتاً، محمول) */
CD_INLINE void fx_mulu64(uint64_t a, uint64_t b, uint64_t *hi, uint64_t *lo)
{
    const uint64_t M = 0xFFFFFFFFu;
    uint64_t a0 = a & M, a1 = a >> 32, b0 = b & M, b1 = b >> 32;
    uint64_t p00 = a0 * b0, p01 = a0 * b1, p10 = a1 * b0, p11 = a1 * b1;
    uint64_t mid = (p00 >> 32) + (p01 & M) + (p10 & M);
    *lo = (mid << 32) | (p00 & M);
    *hi = p11 + (p01 >> 32) + (p10 >> 32) + (mid >> 32);
}

/* جداء 64×64 -> 128 بإشارة */
CD_INLINE fx_i128 fx_mul_i64(int64_t a, int64_t b)
{
    int neg = (a < 0) != (b < 0);
    uint64_t ua = (a < 0) ? (uint64_t)0 - (uint64_t)a : (uint64_t)a;
    uint64_t ub = (b < 0) ? (uint64_t)0 - (uint64_t)b : (uint64_t)b;
    uint64_t hi, lo;
    fx_i128 r;
    fx_mulu64(ua, ub, &hi, &lo);
    r.lo = lo; r.hi = (int64_t)hi;
    return neg ? fx_i128_neg(r) : r;
}

CD_INLINE fx_u128 fx_i128_mag(fx_i128 v, int *neg)
{
    fx_u128 m;
    *neg = (v.hi < 0);
    if (*neg) v = fx_i128_neg(v);
    m.hi = (uint64_t)v.hi; m.lo = v.lo;
    return m;
}

CD_INLINE int fx_u128_ge(fx_u128 a, fx_u128 b)
{
    return a.hi > b.hi || (a.hi == b.hi && a.lo >= b.lo);
}
CD_INLINE int fx_u128_gt(fx_u128 a, fx_u128 b)
{
    return a.hi > b.hi || (a.hi == b.hi && a.lo > b.lo);
}
CD_INLINE fx_u128 fx_u128_add(fx_u128 a, fx_u128 b)
{
    fx_u128 r;
    r.lo = a.lo + b.lo;
    r.hi = a.hi + b.hi + (uint64_t)(r.lo < a.lo);
    return r;
}
CD_INLINE fx_u128 fx_u128_sub(fx_u128 a, fx_u128 b)
{
    fx_u128 r;
    r.lo = a.lo - b.lo;
    r.hi = a.hi - b.hi - (uint64_t)(a.lo < b.lo);
    return r;
}
/* إزاحة لليسار بمقدار k في [0,127] (البتات الزائدة تُهمل) */
CD_INLINE fx_u128 fx_u128_shl(fx_u128 a, int k)
{
    fx_u128 r;
    if (k == 0) return a;
    if (k >= 64) { r.hi = a.lo << (k - 64); r.lo = 0; return r; }
    r.hi = (a.hi << k) | (a.lo >> (64 - k));
    r.lo = a.lo << k;
    return r;
}
/* إزاحة لليمين بمقدار k في [1,63] */
CD_INLINE fx_u128 fx_u128_shr(fx_u128 a, int k)
{
    fx_u128 r;
    r.lo = (a.lo >> k) | (a.hi << (64 - k));
    r.hi = a.hi >> k;
    return r;
}

/* قسمة n / d (d != 0، ويشترط d < 2^127) بخوارزمية الطرح المتكرر: q وr */
CD_INLINE void fx_divmod_u128(fx_u128 n, fx_u128 d, fx_u128 *q, fx_u128 *r)
{
    fx_u128 rem, quo;
    rem.hi = rem.lo = quo.hi = quo.lo = 0;
    for (int i = 127; i >= 0; i--) {
        uint64_t bit = (i >= 64) ? ((n.hi >> (i - 64)) & 1u) : ((n.lo >> i) & 1u);
        rem.hi = (rem.hi << 1) | (rem.lo >> 63);
        rem.lo = (rem.lo << 1) | bit;
        quo.hi = (quo.hi << 1) | (quo.lo >> 63);
        quo.lo <<= 1;
        if (fx_u128_ge(rem, d)) { rem = fx_u128_sub(rem, d); quo.lo |= 1u; }
    }
    *q = quo; *r = rem;
}

/* قسمة n / d مقرَّبة إلى الأقرب (التعادل بعيداً عن الصفر) */
CD_INLINE fx_u128 fx_div_round_u128(fx_u128 n, fx_u128 d)
{
    fx_u128 q, r, one;
    one.hi = 0; one.lo = 1;
    fx_divmod_u128(n, d, &q, &r);
    r = fx_u128_shl(r, 1);                 /* r < d < 2^127 فلا فيض */
    if (fx_u128_ge(r, d)) q = fx_u128_add(q, one);
    return q;
}

/* الجذر الصحيح: أكبر r بحيث r*r <= s (s < 2^128). تعيد r < 2^64. */
CD_INLINE uint64_t fx_isqrt_u128(fx_u128 s)
{
    uint64_t r = 0;
    for (int i = 63; i >= 0; i--) {
        uint64_t c = r | ((uint64_t)1 << i), hi, lo;
        fx_u128 c2;
        fx_mulu64(c, c, &hi, &lo);
        c2.hi = hi; c2.lo = lo;
        if (!fx_u128_gt(c2, s)) r = c;
    }
    return r;
}

/* الجذر مقرَّباً إلى أقرب عدد صحيح (دون تقريب مزدوج) */
CD_INLINE uint64_t fx_isqrt_round_u128(fx_u128 s)
{
    uint64_t r = fx_isqrt_u128(s), hi, lo;
    fx_u128 r2, diff;
    fx_mulu64(r, r, &hi, &lo);
    r2.hi = hi; r2.lo = lo;
    diff = fx_u128_sub(s, r2);              /* s - r^2 >= 0 */
    if (diff.hi > 0 || diff.lo > r) r += 1; /* s > r^2 + r  <=>  sqrt(s) > r + 1/2 */
    return r;
}

/* ====================================================================
 * من 128 بتاً إلى قيمة خام مشبَّعة في [-max, +max]
 * ==================================================================== */

CD_INLINE int64_t fx_mag_to_raw(fx_u128 m, int neg, int64_t max, int *sat)
{
    if (m.hi != 0 || m.lo > (uint64_t)max) {
        if (sat) (*sat)++;
        return neg ? -max : max;
    }
    return neg ? -(int64_t)m.lo : (int64_t)m.lo;
}

/* تثبيت قيمة 128 بتاً (بلا إزاحة) */
CD_INLINE int64_t fx_clamp_i128(fx_i128 v, int64_t max, int *sat)
{
    int neg;
    fx_u128 m = fx_i128_mag(v, &neg);
    return fx_mag_to_raw(m, neg, max, sat);
}

/* (v / 2^k) مقرَّباً إلى الأقرب (التعادل بعيداً عن الصفر)، ثم تشبّع. 1 <= k <= 63 */
CD_INLINE int64_t fx_round_shift_sat(fx_i128 v, int k, int64_t max, int *sat)
{
    int neg;
    fx_u128 m = fx_i128_mag(v, &neg), half;
    half.hi = 0; half.lo = (uint64_t)1 << (k - 1);
    m = fx_u128_shr(fx_u128_add(m, half), k);
    return fx_mag_to_raw(m, neg, max, sat);
}

/* -a مع بقاء الناتج ضمن [-max, +max] حتى لو كان a أصغر قيمة سالبة للنوع */
CD_INLINE int64_t fx_neg_raw(int64_t a, int64_t max)
{
    return (a < -max) ? max : -a;
}

/* ====================================================================
 * الصيغتان (قالب fixed_tpl.h يُضمَّن مرتين)
 * ==================================================================== */

#define FXT_P    fx16
#define FXT_PCD  fx16cd
#define FXT_T    int32_t
#define FXT_FRAC 16
#define FXT_MAX  ((int64_t)INT32_MAX)
#include "fixed_tpl.h"
#undef FXT_P
#undef FXT_PCD
#undef FXT_T
#undef FXT_FRAC
#undef FXT_MAX

#define FXT_P    fx32
#define FXT_PCD  fx32cd
#define FXT_T    int64_t
#define FXT_FRAC 32
#define FXT_MAX  INT64_MAX
#include "fixed_tpl.h"
#undef FXT_P
#undef FXT_PCD
#undef FXT_T
#undef FXT_FRAC
#undef FXT_MAX

/* ---------- التحويل بين الصيغتين ---------- */

/* fx16 -> fx32: دقيق (إزاحة) */
CD_INLINE int64_t fx32_from_fx16(int32_t a) { return (int64_t)a * ((int64_t)1 << 16); }

/* fx32 -> fx16: تقريب إلى الأقرب مع تشبّع */
CD_INLINE int32_t fx16_from_fx32(int64_t a, int *sat)
{
    return (int32_t)fx_round_shift_sat(fx_i128_from_i64(a), 16, (int64_t)INT32_MAX, sat);
}

#endif /* CD_FIXED_H */
