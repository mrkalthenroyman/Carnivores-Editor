/*
 * policy.h - رموز الحالة وسياسة القسمة على صفر
 *
 * القسمة على صفر ليست قاعدة واحدة بل اختيار، ونمرّره كمعامل صريح
 * (بلا متغيرات عامة) حتى تبقى النتائج حتمية وآمنة مع الخيوط.
 *
 *   CD_DIV_IEEE        1/0 = +inf ، -1/0 = -inf ، 0/0 = NaN   (سلوك المعالجات)
 *   CD_DIV_PROJECTIVE  1/0 = inf بلا إشارة (يُمثَّل بـ +inf) ، 0/0 = غير معرّف
 *   CD_DIV_ERROR       لا يُنتج قيمة: يعيد 0 ويبلّغ CD_ERR_DIV_ZERO
 *
 * رموز الحالة ثابتة ولها أسماء نصية (cd_status_name) لتكون مفتاح ترجمة
 * في نظام السجلات (log/) لاحقاً: الكود نفسه والرسالة تتغير حسب اللغة.
 *
 * تنبيه: لا تستعمل -ffast-math، فهو يلغي ضمان وجود inf وNaN.
 */
#ifndef CD_POLICY_H
#define CD_POLICY_H

#include "cd.h"
#include <math.h>   /* INFINITY, NAN, signbit */

#ifndef CD_EPS
#ifdef CD_USE_FLOAT
#define CD_EPS 1e-4
#else
#define CD_EPS 1e-9
#endif
#endif

/* تسامح نسبي لمقارنات تقارب الخوارزميات (يُضرب في مقياس المصفوفة) */
#ifndef CD_REL_EPS
#ifdef CD_USE_FLOAT
#define CD_REL_EPS 1e-5
#else
#define CD_REL_EPS 1e-12
#endif
#endif

#include "status.h"   /* cd_status و cd_status_name */



typedef enum {
    CD_DIV_IEEE = 0,
    CD_DIV_PROJECTIVE = 1,
    CD_DIV_ERROR = 2
} cd_div_policy;

/* a / b حسب السياسة. st اختياري (قد يكون NULL). */
CD_INLINE cd_real cd_rdiv(cd_real a, cd_real b, cd_div_policy p, cd_status *st)
{
    if (st) *st = CD_OK;
    if (b != (cd_real)0) return a / b;   /* القسمة العادية (وb=NaN يعطي NaN) */

    /* المقسوم عليه صفر (+0 أو -0): نحسم النتيجة صراحةً دون الاعتماد
       على سلوك المترجم في القسمة على صفر. */
    int a_nan  = (a != a);
    int a_zero = (a == (cd_real)0);

    switch (p) {
    case CD_DIV_ERROR:
        if (st) *st = CD_ERR_DIV_ZERO;
        return (cd_real)0;
    case CD_DIV_PROJECTIVE:
        if (a_nan || a_zero) {
            if (st) *st = CD_ERR_INDETERMINATE;
            return (cd_real)NAN;
        }
        return (cd_real)INFINITY;        /* ∞ بلا إشارة */
    case CD_DIV_IEEE:
    default:
        if (a_nan || a_zero) return (cd_real)NAN;
        return ((signbit(a) != 0) != (signbit(b) != 0))
                   ? -(cd_real)INFINITY : (cd_real)INFINITY;
    }
}

/* cd_mul مع إبلاغ صريح: CD_ERR_DIM لبُعد غير صالح (والخرج لا يُلمس) */
CD_INLINE cd_status cd_mul_s(cd_real *out, const cd_real *x, const cd_real *y, int n)
{
    if (!cd_valid_dim(n)) return CD_ERR_DIM;
    cd_mul(out, x, y, n);
    return CD_OK;
}

/* ---------- R1.6: مقلوب كايلي-ديكسون وفق سياسة القسمة ---------- */

/*
 * تحسب مقلوب عنصر كايلي-ديكسون x^-1 = conj(x) / |x|^2 وفق سياسة القسمة p.
 *   out : العنصر الناتج بطول n (يسمح بأن يتداخل مع x).
 *   x   : العنصر المدخل بطول n.
 *   n   : البُعد (قوة للعدد 2).
 *   p   : سياسة القسمة (IEEE / PROJECTIVE / ERROR).
 *
 * سلوك العنصر الصفري:
 *   n = 1 : مقلوب العدد الحقيقي، أي 1/0 تماماً كما في cd_rdiv
 *           (IEEE: ±inf حسب إشارة الصفر، PROJECTIVE: inf، ERROR: CD_ERR_DIV_ZERO).
 *   n > 1 : لا يوجد "اتجاه" وحيد للانهاية، فالمقلوب يُحسب مكوّناً مكوّناً:
 *           IEEE يعطي متجه NaN، PROJECTIVE يبلّغ CD_ERR_INDETERMINATE،
 *           ERROR يبلّغ CD_ERR_DIV_ZERO ويعيد الصفر.
 */
CD_INLINE cd_status cd_inv_p(cd_real *out, const cd_real *x, int n, cd_div_policy p)
{
    if (!cd_valid_dim(n)) return CD_ERR_DIM;

    if (n == 1) {                       /* عدد حقيقي: 1/x وفق السياسة */
        cd_status s1;
        out[0] = cd_rdiv((cd_real)1, x[0], p, &s1);
        return s1;
    }

    cd_real n2 = cd_norm2(x, n);
    cd_real conj_x[CD_MAX_DIM], tmp[CD_MAX_DIM];
    cd_conj(conj_x, x, n);

    cd_status st = CD_OK, s;
    for (int i = 0; i < n; i++) {
        tmp[i] = cd_rdiv(conj_x[i], n2, p, &s);
        if (st == CD_OK) st = s;
    }
    cd_copy(out, tmp, n);
    return st;
}


#endif /* CD_POLICY_H */
