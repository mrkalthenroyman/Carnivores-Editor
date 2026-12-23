/*
 * numsys.h - أنظمة عددية أخرى غير الأعداد الحقيقية العادية
 *
 *   1) كايلي-ديكسون المعمَّم بمعامل mu لكل مستوى (أعداد منفصلة، مزدوجة، ...)
 *   2) الأعداد المزدوجة (dual) للاشتقاق التلقائي الأمامي الدقيق
 *   3) المستقيم الإسقاطي [num:den] مع الحالات غير المعرّفة
 *   4) متجهات الحالة المركبة (سعات) للميكانيك الكمي
 *
 * الخصائص المقيسة للجبر المعمَّم (double، 200 عيّنة عشوائية لكل تركيبة، كل التراكيب
 * الممكنة لـ mu في {-1,0,+1} عند n = 2 و4 و8، انظر tests/test_numsys.c):
 *   - x x* حقيقي دائماً ويساوي q(x) في كل التراكيب (حتى n = 16: 81 تركيبة).
 *   - n = 2 : تبادلي وتجميعي دائماً. فيه قواسم صفر لكل mu ≠ -1.
 *   - n = 4 : تجميعي وبديل في كل التراكيب التسع، وغير تبادلي. فيه قواسم صفر
 *             إلا عند mu = (-1,-1) (الرباعيات).
 *   - n = 8 : بديل وغير تجميعي في كل التراكيب السبع والعشرين، وq مضروبة.
 *             فيه قواسم صفر إلا عند (-1,-1,-1) (الثمانيات).
 *   - n = 16: ليس بديلاً حتى مع mu = +1 في المستوى الأخير.
 *   - مطابق للأدبيات: mu = (-1,+1) رباعيات منفصلة (تجميعية، غير تبادلية، قواسم صفر)،
 *     و mu = (-1,-1,+1) ثمانيات منفصلة (بديلة، غير تجميعية، قواسم صفر).
 *   - mu = -1 في كل المستويات يطابق cd_mul بالبت (n = 1..64).
 *
 * قواعد المكتبة: لا تخصيص ديناميكي، لا متغيرات عامة. نوع العدد هو cd_real.
 * كل دالة قد تفشل تعيد cd_status، وتبقى المخرجات سليمة حين لا يمكن الحساب.
 */
#ifndef CD_NUMSYS_H
#define CD_NUMSYS_H

#include "vec.h"

/* ====================================================================
 * 1) كايلي-ديكسون المعمَّم
 *
 *    (a, b) (c, d) = (a c + mu d* b ,  d a + b c*)       conj(a, b) = (a*, -b)
 *
 * mu = -1 : القاعدة المعتادة (مركبة، رباعيات، ثمانيات، سيدينيون)
 * mu = +1 : أعداد "منفصلة" (split): j*j = +1، فيها قواسم صفر من البعد 2
 * mu =  0 : أعداد "مزدوجة" (dual): e*e = 0
 *
 * mu[L] هو معامل المستوى L الذي يبني البعد 2^(L+1) من 2^L (L = 0 .. log2(n)-1).
 * الصيغة التربيعية الحقيقية  x x* = q(x)  حيث  q(a,b) = q(a) - mu q(b)،
 * أي أن إشارة المكوّن i هي حاصل ضرب (-mu[L]) على بتّات i المضبوطة.
 * ==================================================================== */

/* عدد المستويات = log2(CD_MAX_DIM) على الأكثر. 12 تكفي حتى 4096 (كانت 6 فقط،
   فتقرأ cdg_mul خارج مصفوفة mu عند CD_MAX_DIM > 64). */
#define CDG_MAX_LEVELS 12
#if CD_MAX_DIM > 4096
#error "CD_MAX_DIM > 4096 needs a larger CDG_MAX_LEVELS"
#endif

CD_INLINE int cdg_levels(int n)
{
    int L = 0;
    while ((1 << L) < n) L++;
    return L;
}

/* يملأ كل المستويات بالقيمة نفسها (مثلاً -1 للقاعدة المعتادة) */
CD_INLINE void cdg_fill(signed char *mu, signed char value)
{
    for (int i = 0; i < CDG_MAX_LEVELS; i++) mu[i] = value;
}

static void cdg_mul_rec(cd_real *out, const cd_real *x, const cd_real *y,
                        int n, const signed char *mu, cd_real *scratch)
{
    if (n == 1) { out[0] = x[0] * y[0]; return; }
    const int h = n / 2;
    const cd_real *a = x, *b = x + h, *c = y, *d = y + h;
    cd_real *ac = scratch, *dcb = scratch + h, *da = scratch + 2 * h;
    cd_real *bcc = scratch + 3 * h, *tmp = scratch + 4 * h, *sub = scratch + 5 * h;
    const signed char m = mu[cdg_levels(h)];

    cdg_mul_rec(ac, a, c, h, mu, sub);
    cd_conj(tmp, d, h);
    cdg_mul_rec(dcb, tmp, b, h, mu, sub);
    cdg_mul_rec(da, d, a, h, mu, sub);
    cd_conj(tmp, c, h);
    cdg_mul_rec(bcc, b, tmp, h, mu, sub);

    for (int i = 0; i < h; i++) {
        out[i]     = (m < 0) ? ac[i] - dcb[i] : (m > 0) ? ac[i] + dcb[i] : ac[i];
        out[h + i] = da[i] + bcc[i];
    }
}

/* out = x * y في الجبر المعمَّم (يسمح بتداخل out مع المدخلات) */
CD_INLINE cd_status cdg_mul(cd_real *out, const cd_real *x, const cd_real *y,
                            int n, const signed char *mu)
{
    if (!cd_valid_dim(n)) return CD_ERR_DIM;
    for (int L = 0; L < cdg_levels(n); L++)
        if (mu[L] < -1 || mu[L] > 1) return CD_ERR_INDEX;
    cd_real scratch[5 * CD_MAX_DIM], res[CD_MAX_DIM];
    cdg_mul_rec(res, x, y, n, mu, scratch);
    cd_copy(out, res, n);
    return CD_OK;
}

/* الصيغة التربيعية الحقيقية q(x) = x x* (قد تكون سالبة أو صفراً لعنصر غير صفري) */
CD_INLINE cd_real cdg_quad(const cd_real *x, int n, const signed char *mu)
{
    cd_real s = (cd_real)0;
    for (int i = 0; i < n; i++) {
        int sign = 1;
        for (int L = 0; (1 << L) < n; L++)
            if (i & (1 << L)) sign *= -mu[L];
        s += (cd_real)sign * x[i] * x[i];
    }
    return s;
}

/*
 * المقلوب x^-1 = conj(x) / q(x) حسب سياسة القسمة. العناصر "الصفرية" (q = 0، وقد تكون
 * غير صفرية في الجبر المنفصل) لا مقلوب لها، فتتبع السياسة: الأفضل CD_DIV_ERROR
 * لتحصل على CD_ERR_DIV_ZERO.
 */
CD_INLINE cd_status cdg_inv(cd_real *out, const cd_real *x, int n,
                            const signed char *mu, cd_div_policy p)
{
    if (!cd_valid_dim(n)) return CD_ERR_DIM;
    cd_real q = cdg_quad(x, n, mu), tmp[CD_MAX_DIM];
    cd_status st = CD_OK, s;
    cd_conj(tmp, x, n);
    for (int i = 0; i < n; i++) {
        tmp[i] = cd_rdiv(tmp[i], q, p, &s);
        if (st == CD_OK) st = s;
    }
    cd_copy(out, tmp, n);
    return st;
}

/* ====================================================================
 * 2) الأعداد المزدوجة: اشتقاق تلقائي أمامي دقيق
 *
 * dual = re + du*eps مع eps^2 = 0. تمرير dual_var(x) (مشتقته 1) في أي تعبير
 * يعطي قيمته ومشتقته في الوقت نفسه، بقواعد الاشتقاق الدقيقة (لا فروق مركزية).
 * الحالات الحدية (قسمة على صفر، sqrt(0)، log(0)) تتبع سلوك IEEE: inf أو NaN.
 * ==================================================================== */

typedef struct { cd_real re, du; } dual;

CD_INLINE dual dual_const(cd_real c) { dual r = {c, (cd_real)0}; return r; }
CD_INLINE dual dual_var(cd_real x)   { dual r = {x, (cd_real)1}; return r; }

CD_INLINE dual dual_add(dual a, dual b) { dual r = {a.re + b.re, a.du + b.du}; return r; }
CD_INLINE dual dual_sub(dual a, dual b) { dual r = {a.re - b.re, a.du - b.du}; return r; }
CD_INLINE dual dual_neg(dual a)         { dual r = {-a.re, -a.du}; return r; }
CD_INLINE dual dual_mul(dual a, dual b)
{
    dual r = {a.re * b.re, a.du * b.re + a.re * b.du};
    return r;
}
CD_INLINE dual dual_div(dual a, dual b)
{
    dual r = {a.re / b.re, (a.du * b.re - a.re * b.du) / (b.re * b.re)};
    return r;
}
CD_INLINE dual dual_sqrt(dual a)
{
    cd_real s = (cd_real)sqrt((double)a.re);
    dual r = {s, a.du / ((cd_real)2 * s)};
    return r;
}
CD_INLINE dual dual_exp(dual a)
{
    cd_real e = (cd_real)exp((double)a.re);
    dual r = {e, a.du * e};
    return r;
}
CD_INLINE dual dual_log(dual a)
{
    dual r = {(cd_real)log((double)a.re), a.du / a.re};
    return r;
}
CD_INLINE dual dual_sin(dual a)
{
    dual r = {(cd_real)sin((double)a.re), a.du * (cd_real)cos((double)a.re)};
    return r;
}
CD_INLINE dual dual_cos(dual a)
{
    dual r = {(cd_real)cos((double)a.re), -a.du * (cd_real)sin((double)a.re)};
    return r;
}
/* a^p بأس حقيقي ثابت p */
CD_INLINE dual dual_pow(dual a, cd_real p)
{
    dual r;
    if (p == (cd_real)0) { r.re = (cd_real)1; r.du = (cd_real)0; return r; }
    r.re = (cd_real)pow((double)a.re, (double)p);
    r.du = p * (cd_real)pow((double)a.re, (double)(p - (cd_real)1)) * a.du;
    return r;
}

/* ---- تدرج متعدد المتغيرات ---- */

#ifndef AD_MAX_VARS
#define AD_MAX_VARS 64
#endif

typedef dual (*ad_fn)(const dual *x, int n, void *ctx);

/* grad[i] = df/dx_i ، وvalue (اختياري) = f(x). n تمريرة، واحدة لكل متغير. */
CD_INLINE cd_status ad_gradient(ad_fn f, const cd_real *x, int n,
                                cd_real *grad, cd_real *value, void *ctx)
{
    dual xs[AD_MAX_VARS], r = {0, 0};
    if (n < 1 || n > AD_MAX_VARS) return CD_ERR_DIM;
    for (int i = 0; i < n; i++) xs[i] = dual_const(x[i]);
    for (int k = 0; k < n; k++) {
        xs[k].du = (cd_real)1;
        r = f(xs, n, ctx);
        grad[k] = r.du;
        xs[k].du = (cd_real)0;
    }
    if (value) *value = r.re;
    return CD_OK;
}

/* المشتق الاتجاهي df/dt عند x في الاتجاه d (تمريرة واحدة) */
CD_INLINE cd_status ad_directional(ad_fn f, const cd_real *x, const cd_real *d, int n,
                                   cd_real *value, cd_real *deriv, void *ctx)
{
    dual xs[AD_MAX_VARS], r;
    if (n < 1 || n > AD_MAX_VARS) return CD_ERR_DIM;
    for (int i = 0; i < n; i++) { xs[i].re = x[i]; xs[i].du = d[i]; }
    r = f(xs, n, ctx);
    if (value) *value = r.re;
    if (deriv) *deriv = r.du;
    return CD_OK;
}

/* ====================================================================
 * 3) المستقيم الإسقاطي الحقيقي
 *
 * قيمة محدودة x تُمثَّل [x:1]، واللانهاية الوحيدة (بلا إشارة) [1:0].
 * العمليات تعمل على الإحداثيات المتجانسة، والحالات غير المعرّفة هي التي تعطي
 * [0:0]: ∞+∞، ∞-∞، 0·∞، 0/0، ∞/∞. تُبلَّغ كـ CD_ERR_INDETERMINATE.
 * تجاوز المدى (نتيجة محدودة لا تُمثَّل) يُبلَّغ كـ CD_ERR_NON_FINITE.
 * ==================================================================== */

typedef struct { cd_real num, den; } pr;

/* يبني القيمة القانونية من إحداثيات متجانسة */
CD_INLINE cd_status pr_make(pr *out, cd_real num, cd_real den)
{
    if (!isfinite((double)num) || !isfinite((double)den)) return CD_ERR_NON_FINITE;
    if (num == (cd_real)0 && den == (cd_real)0) return CD_ERR_INDETERMINATE;
    if (den == (cd_real)0) { out->num = (cd_real)1; out->den = (cd_real)0; return CD_OK; }
    cd_real v = num / den;
    if (!isfinite((double)v)) return CD_ERR_NON_FINITE;
    out->num = v; out->den = (cd_real)1;
    return CD_OK;
}

CD_INLINE pr pr_inf(void)             { pr r = {(cd_real)1, (cd_real)0}; return r; }
CD_INLINE int pr_is_inf(pr a)         { return a.den == (cd_real)0; }
CD_INLINE cd_status pr_from_real(pr *out, cd_real x)
{
    if (isinf((double)x)) { *out = pr_inf(); return CD_OK; }   /* ±inf هي النقطة نفسها */
    return pr_make(out, x, (cd_real)1);
}
/* يعيد 1 ويكتب القيمة إن كانت محدودة، و0 إن كانت ∞ */
CD_INLINE int pr_to_real(pr a, cd_real *x)
{
    if (pr_is_inf(a)) return 0;
    *x = a.num;
    return 1;
}
CD_INLINE int pr_eq(pr a, pr b)
{
    if (pr_is_inf(a) || pr_is_inf(b)) return pr_is_inf(a) && pr_is_inf(b);
    return a.num == b.num;
}

CD_INLINE cd_status pr_add(pr *out, pr a, pr b)
{
    return pr_make(out, a.num * b.den + a.den * b.num, a.den * b.den);
}
CD_INLINE cd_status pr_neg(pr *out, pr a)
{
    if (pr_is_inf(a)) { *out = pr_inf(); return CD_OK; }      /* -∞ = ∞ */
    return pr_make(out, -a.num, a.den);
}
CD_INLINE cd_status pr_sub(pr *out, pr a, pr b)
{
    pr nb;
    cd_status st = pr_neg(&nb, b);
    if (st != CD_OK) return st;
    return pr_add(out, a, nb);
}
CD_INLINE cd_status pr_mul(pr *out, pr a, pr b)
{
    return pr_make(out, a.num * b.num, a.den * b.den);
}
CD_INLINE cd_status pr_div(pr *out, pr a, pr b)
{
    return pr_make(out, a.num * b.den, a.den * b.num);
}

/* ====================================================================
 * 4) متجهات الحالة المركبة (سعات)
 *
 * حالة كمية = متجه من N سعة مركبة. الجداء الداخلي هرميتي <a|b> = sum conj(a_i) b_i
 * (مضاد للخطية في الأول، خطي في الثاني). المصفوفات كثيفة بترتيب الصفوف ويوفر
 * المستدعي ذاكرتها (حجمها N*N)، فلا نخبئ مصفوفات كبيرة.
 * ==================================================================== */

#ifndef QV_MAX_DIM
#define QV_MAX_DIM 1024
#endif

typedef struct { cd_real re, im; } cplx;

CD_INLINE cplx cx_make(cd_real re, cd_real im) { cplx c = {re, im}; return c; }
CD_INLINE cplx cx_add(cplx a, cplx b)  { return cx_make(a.re + b.re, a.im + b.im); }
CD_INLINE cplx cx_sub(cplx a, cplx b)  { return cx_make(a.re - b.re, a.im - b.im); }
CD_INLINE cplx cx_conj(cplx a)         { return cx_make(a.re, -a.im); }
CD_INLINE cplx cx_mul(cplx a, cplx b)
{
    return cx_make(a.re * b.re - a.im * b.im, a.re * b.im + a.im * b.re);
}
CD_INLINE cplx cx_scale(cplx a, cd_real s) { return cx_make(a.re * s, a.im * s); }
CD_INLINE cd_real cx_abs2(cplx a)      { return a.re * a.re + a.im * a.im; }

CD_INLINE cplx qv_inner(const cplx *a, const cplx *b, int N)
{
    cplx s = cx_make(0, 0);
    for (int i = 0; i < N; i++) s = cx_add(s, cx_mul(cx_conj(a[i]), b[i]));
    return s;
}

CD_INLINE cd_real qv_norm2(const cplx *a, int N)
{
    cd_real s = (cd_real)0;
    for (int i = 0; i < N; i++) s += cx_abs2(a[i]);
    return s;
}

/* a / |a| حسب سياسة القسمة (الحالة الصفرية تعالجها السياسة) */
CD_INLINE cd_status qv_normalize(cplx *out, const cplx *a, int N, cd_div_policy p)
{
    cd_real len = (cd_real)sqrt((double)qv_norm2(a, N));
    cd_status st = CD_OK, s;
    if (N < 1 || N > QV_MAX_DIM) return CD_ERR_DIM;
    for (int i = 0; i < N; i++) {
        cplx t;
        t.re = cd_rdiv(a[i].re, len, p, &s); if (st == CD_OK) st = s;
        t.im = cd_rdiv(a[i].im, len, p, &s); if (st == CD_OK) st = s;
        out[i] = t;
    }
    return st;
}

/* جداء تنسوري: out[i*nb + j] = a[i] * b[j]. out لا يتداخل مع المدخلين. */
CD_INLINE cd_status qv_tensor(cplx *out, const cplx *a, int na, const cplx *b, int nb)
{
    if (na < 1 || nb < 1 || na * nb > QV_MAX_DIM) return CD_ERR_DIM;
    for (int i = 0; i < na; i++)
        for (int j = 0; j < nb; j++) out[i * nb + j] = cx_mul(a[i], b[j]);
    return CD_OK;
}

/* out = U x لمصفوفة كثيفة U (N*N). يسمح بتداخل out مع x. */
CD_INLINE cd_status qv_apply(cplx *out, const cplx *U, const cplx *x, int N)
{
    cplx tmp[QV_MAX_DIM];
    if (N < 1 || N > QV_MAX_DIM) return CD_ERR_DIM;
    for (int i = 0; i < N; i++) {
        cplx s = cx_make(0, 0);
        for (int j = 0; j < N; j++) s = cx_add(s, cx_mul(U[i * N + j], x[j]));
        tmp[i] = s;
    }
    for (int i = 0; i < N; i++) out[i] = tmp[i];
    return CD_OK;
}

/* أكبر انحراف لـ U†U عن I (صفر = وحدوية تماماً) */
CD_INLINE double qv_unitary_error(const cplx *U, int N)
{
    double worst = 0;
    for (int i = 0; i < N; i++)
        for (int j = 0; j < N; j++) {
            cplx s = cx_make(0, 0);
            for (int k = 0; k < N; k++) s = cx_add(s, cx_mul(cx_conj(U[k * N + i]), U[k * N + j]));
            if (i == j) s.re -= (cd_real)1;
            double e = sqrt((double)cx_abs2(s));
            if (e > worst) worst = e;
        }
    return worst;
}

#endif /* CD_NUMSYS_H */
