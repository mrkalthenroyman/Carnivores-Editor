/*
 * cdtab.h - الجزء الصحيح (بلا أي عملية عشرية) من جبر كايلي-ديكسون
 *
 * فحص البُعد، وجدول الضرب بصيغته المغلقة. مفصول عن cd.h عمداً ليمكن بناء
 * حساب ثابت الفاصلة (fixed.h) دون أي اعتماد على float أو double، ويُتحقق من
 * ذلك بمترجم يمنع سجلات الفاصلة العائمة (-mgeneral-regs-only).
 */
#ifndef CD_CDTAB_H
#define CD_CDTAB_H

#ifndef CD_MAX_DIM
#define CD_MAX_DIM 64
#endif

#define CD_INLINE static inline

/* n صالح: قوة للعدد 2 بين 1 وCD_MAX_DIM */
CD_INLINE int cd_valid_dim(int n)
{
    return n >= 1 && n <= CD_MAX_DIM && (n & (n - 1)) == 0;
}

/* ---------- جدول الضرب الصريح (n*n خانة) ---------- */

/*
 * في جبر كايلي-ديكسون يكون جداء محورين دائماً ± محور واحد:
 *
 *       e_i * e_j = s(i, j) * e_(i XOR j)          s = +1 أو -1
 *
 * (مُتحقَّق منه لكل الخانات حتى n = 256: 65536 خانة). ونعدّ الإشارات: عدد
 * الخانات الموجبة n(n+1)/2 والسالبة n(n-1)/2 (في 16D: 136 و120).
 * الإشارة تُحسب بصيغة مغلقة بنزول المستويات دون أي ضرب عشري، فتصلح للأعداد
 * الصحيحة وثابتة الفاصلة (حيث الضرب مكلف أو غير دقيق).
 */
CD_INLINE int cd_basis_sign(int i, int j, int n)
{
    int sign = 1;
    while (n > 1) {
        const int h = n / 2;
        const int ih = (i >= h), jh = (j >= h);
        int ri = ih ? i - h : i, rj = jh ? j - h : j;
        if (!ih && jh) {                  /* (a,0)(0,d) = (0, d a)      */
            int t = ri; ri = rj; rj = t;
        } else if (ih && !jh) {           /* (0,b)(c,0) = (0, b c*)     */
            if (rj != 0) sign = -sign;
        } else if (ih && jh) {            /* (0,b)(0,d) = (-d* b, 0)    */
            if (rj == 0) sign = -sign;
            int t = ri; ri = rj; rj = t;
        }                                 /* (a,0)(c,0) = (a c, 0)      */
        i = ri; j = rj; n = h;
    }
    return sign;
}

/* يملأ tbl (n*n بترتيب الصفوف) بإشارات e_i * e_j. يعيد 0 إن كان n غير صالح. */
CD_INLINE int cd_sign_table(signed char *tbl, int n)
{
    if (!cd_valid_dim(n)) return 0;
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++) tbl[i * n + j] = (signed char)cd_basis_sign(i, j, n);
    return 1;
}

#endif /* CD_CDTAB_H */
