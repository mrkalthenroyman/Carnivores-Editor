/*
 * cd.h - جبر كايلي-ديكسون (Cayley-Dickson) بلغة C11
 *
 * يولّد السلسلة كلها بقاعدة واحدة:
 *     1 حقيقية، 2 مركبة، 4 رباعيات، 8 ثمانيات، 16 سيدينيون، 32، 64 ...
 *
 * القاعدة:   (a, b) * (c, d) = (a*c - conj(d)*b ,  d*a + b*conj(c))
 * المرافق:   conj((a, b))    = (conj(a), -b)
 *
 * الخصائص (مُثبتة في tests/test_cd.c):
 *     n = 1,2,4 : تجميعي          | n = 2 فقط: تبادلي
 *     n = 8     : غير تجميعي لكنه بديل (alternative) وله قسمة
 *     n = 16    : فيه قواسم الصفر ولا يحقق |xy| = |x||y|
 *
 * قواعد المكتبة:
 *   - لا تخصيص ديناميكي، لا استثناءات، لا اعتماد على نظام تشغيل.
 *   - عدد الأبعاد n قوة للعدد 2 وn <= CD_MAX_DIM (الافتراضي 64).
 *   - يمكن تبديل نوع العدد:  -DCD_USE_FLOAT  أو  -DCD_REAL=<type>
 *   - المخرجات يمكن أن تشير إلى نفس مصفوفة المدخلات (aliasing آمن).
 *
 * تنبيه: الضرب هنا غير تجميعي من n=8. اصطلاحنا الثابت: الضرب يُنفَّذ
 * دائماً حسب الأقواس التي يكتبها المستخدم، ولا نعيد ترتيبها تلقائياً.
 */
#ifndef CD_H
#define CD_H

#include "cdtab.h"   /* CD_MAX_DIM، CD_INLINE، cd_valid_dim، جدول الإشارات (بلا فاصلة عائمة) */


#ifndef CD_REAL
#ifdef CD_USE_FLOAT
#define CD_REAL float
#else
#define CD_REAL double
#endif
#endif

#ifndef CD_SQRT
#include <math.h>
#define CD_SQRT sqrt
#endif

typedef CD_REAL cd_real;


/* ---------- عمليات أساسية ---------- */

CD_INLINE void cd_copy(cd_real *out, const cd_real *x, int n)
{
    for (int i = 0; i < n; i++) out[i] = x[i];
}

CD_INLINE void cd_zero(cd_real *out, int n)
{
    for (int i = 0; i < n; i++) out[i] = (cd_real)0;
}

/* الوحدة: 1 */
CD_INLINE void cd_one(cd_real *out, int n)
{
    cd_zero(out, n);
    out[0] = (cd_real)1;
}

/* عنصر الأساس e_k (k من 0 إلى n-1) */
CD_INLINE void cd_basis(cd_real *out, int n, int k)
{
    cd_zero(out, n);
    out[k] = (cd_real)1;
}

CD_INLINE void cd_add(cd_real *out, const cd_real *x, const cd_real *y, int n)
{
    for (int i = 0; i < n; i++) out[i] = x[i] + y[i];
}

CD_INLINE void cd_sub(cd_real *out, const cd_real *x, const cd_real *y, int n)
{
    for (int i = 0; i < n; i++) out[i] = x[i] - y[i];
}

CD_INLINE void cd_neg(cd_real *out, const cd_real *x, int n)
{
    for (int i = 0; i < n; i++) out[i] = -x[i];
}

CD_INLINE void cd_scale(cd_real *out, const cd_real *x, cd_real s, int n)
{
    for (int i = 0; i < n; i++) out[i] = x[i] * s;
}

/* المرافق: يُبقي الجزء الحقيقي ويعكس إشارة الباقي */
CD_INLINE void cd_conj(cd_real *out, const cd_real *x, int n)
{
    out[0] = x[0];
    for (int i = 1; i < n; i++) out[i] = -x[i];
}

CD_INLINE cd_real cd_dot(const cd_real *x, const cd_real *y, int n)
{
    cd_real s = (cd_real)0;
    for (int i = 0; i < n; i++) s += x[i] * y[i];
    return s;
}

/* مربع القياس |x|^2 */
CD_INLINE cd_real cd_norm2(const cd_real *x, int n)
{
    return cd_dot(x, x, n);
}

CD_INLINE cd_real cd_norm(const cd_real *x, int n)
{
    return (cd_real)CD_SQRT((double)cd_norm2(x, n));
}

/* ---------- الضرب (قاعدة كايلي-ديكسون التراجعية) ---------- */

/*
 * scratch: ذاكرة مؤقتة بحجم 5*n على الأقل، تُقتطع منها حصة كل مستوى.
 * out يجب ألا يتداخل مع x أو y هنا (الغلاف cd_mul يعالج ذلك).
 */
static void cd_mul_rec(cd_real *out, const cd_real *x, const cd_real *y,
                       int n, cd_real *scratch)
{
    if (n == 1) {
        out[0] = x[0] * y[0];
        return;
    }
    const int h = n / 2;
    const cd_real *a = x,     *b = x + h;
    const cd_real *c = y,     *d = y + h;

    cd_real *ac  = scratch;
    cd_real *dcb = scratch + h;
    cd_real *da  = scratch + 2 * h;
    cd_real *bcc = scratch + 3 * h;
    cd_real *tmp = scratch + 4 * h;
    cd_real *sub = scratch + 5 * h;   /* لمستويات أعمق، تُعاد كل مرة */

    cd_mul_rec(ac, a, c, h, sub);                /* a*c          */

    cd_conj(tmp, d, h);
    cd_mul_rec(dcb, tmp, b, h, sub);             /* conj(d)*b    */

    cd_mul_rec(da, d, a, h, sub);                /* d*a          */

    cd_conj(tmp, c, h);
    cd_mul_rec(bcc, b, tmp, h, sub);             /* b*conj(c)    */

    for (int i = 0; i < h; i++) {
        out[i]     = ac[i] - dcb[i];
        out[h + i] = da[i] + bcc[i];
    }
}

/*
 * out = x * y   (يسمح بأن يكون out هو x أو y)
 *
 * n يجب أن يكون قوة للعدد 2 وn <= CD_MAX_DIM (cd_valid_dim). عند بُعد غير صالح
 * لا توجد نتيجة: يُصفَّر الخرج إن كان 1 <= n <= CD_MAX_DIM ولا يُلمس غير ذلك،
 * ولا يحدث انهيار (كان n=0 ينهار وn=3 يعطي نتيجة خاطئة بصمت). لإبلاغ الخطأ
 * صراحةً استعمل cd_mul_s من policy.h.
 */
CD_INLINE void cd_mul(cd_real *out, const cd_real *x, const cd_real *y, int n)
{
    if (!cd_valid_dim(n)) {
        if (n > 0 && n <= CD_MAX_DIM) cd_zero(out, n);
        return;
    }
    cd_real scratch[5 * CD_MAX_DIM];
    cd_real res[CD_MAX_DIM];
    cd_mul_rec(res, x, y, n, scratch);
    cd_copy(out, res, n);
}

/*
 * المقلوب x^-1 = conj(x) / |x|^2 . يعيد 1 عند النجاح، 0 إذا كان |x|^2 = 0.
 * (سياسة القسمة على صفر ستُضاف لاحقاً كإعداد: IEEE / PROJECTIVE / ERROR.)
 * تنبيه: في n >= 16 يوجد مقلوب لكل عنصر غير صفري، لكن
 * x^-1 * (x*y) لا يساوي y بالضرورة بسبب عدم التجميع.
 */
CD_INLINE int cd_inv(cd_real *out, const cd_real *x, int n)
{
    cd_real n2 = cd_norm2(x, n);
    if (n2 == (cd_real)0) return 0;
    cd_conj(out, x, n);
    cd_scale(out, out, (cd_real)1 / n2, n);
    return 1;
}

/*
 * مصفوفة الضرب من اليسار: M (n*n بترتيب الصفوف) بحيث M * y = x * y.
 * العمود j هو x * e_j. هذه هي الحلقة بين المكتبة والفيزياء:
 * أي عدد كايلي-ديكسون يصبح تحويلاً خطياً 16x16 مثلاً.
 */
CD_INLINE void cd_left_matrix(cd_real *M, const cd_real *x, int n)
{
    cd_real e[CD_MAX_DIM], col[CD_MAX_DIM];
    for (int j = 0; j < n; j++) {
        cd_basis(e, n, j);
        cd_mul(col, x, e, n);
        for (int i = 0; i < n; i++) M[i * n + j] = col[i];
    }
}

/*
 * ضرب كايلي-ديكسون عبر الجدول: out[i XOR j] += s(i,j) x[i] y[j]. يطابق cd_mul
 * (للأعداد الصحيحة الصغيرة تطابقاً تاماً بالبت، وللعشرية إلى ترتيب التجميع).
 * يسمح بتداخل out مع المدخلات. بُعد غير صالح: يُصفَّر الخرج كما في cd_mul.
 */
CD_INLINE void cd_mul_tab(cd_real *out, const cd_real *x, const cd_real *y, int n,
                          const signed char *tbl)
{
    cd_real res[CD_MAX_DIM];
    if (!cd_valid_dim(n)) {
        if (n > 0 && n <= CD_MAX_DIM) cd_zero(out, n);
        return;
    }
    cd_zero(res, n);
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++) {
            cd_real t = x[i] * y[j];
            res[i ^ j] += (tbl[i * n + j] > 0) ? t : -t;
        }
    cd_copy(out, res, n);
}

#endif /* CD_H */
