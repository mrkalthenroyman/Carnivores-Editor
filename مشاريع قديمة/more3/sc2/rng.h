/*
 * rng.h - عشوائية حتمية وتجزئة وضوضاء إجرائية
 *
 * الغاية: فكرة البعد -1. كيان غير موجود في الذاكرة يُعاد توليده من
 * (seed العالم، معرّف الكيان، وسم) بالشكل نفسه كل مرة، وبأي ترتيب توليد.
 * لذلك لكل كيان **مجرى عشوائي مستقل** يُشتق من تجزئة المعرّف، لا من
 * مولّد عالمي مشترك يتغير حسب ترتيب الاستدعاء.
 *
 * عقد الحتمية (قرار D4 في docs/MATH_SPEC.md):
 *   - كل ما هو أعداد صحيحة (rng_next، rng_hash، rng_below، rng_u32،
 *     rng_uniform، rng_gauss_exact) متطابق بالبت على كل منصة ومترجم.
 *   - ما يعتمد على libm (rng_gauss بطريقة Box-Muller) وما يعتمد على
 *     الفاصلة العائمة بالتراكم (الضوضاء الإجرائية، الاتجاهات والدورانات
 *     العشوائية) متطابق على البناء نفسه فقط. قد يدمج clang الضرب والجمع
 *     (FMA) بخلاف gcc، فاستعمل -ffp-contract=off حيث تلزم الحتمية.
 *
 * ليست مولّدات تشفيرية: لا تستعملها للأسرار.
 */
#ifndef CD_RNG_H
#define CD_RNG_H

#include <stdint.h>
#include "vec.h"

/* ---------- مولّد xoshiro256** ---------- */

typedef struct { uint64_t s[4]; } rng_t;

/* دالة خلط 64 بت (مرحلة الإنهاء في SplitMix64): عديمة الحالة */
CD_INLINE uint64_t rng_mix64(uint64_t x)
{
    x ^= x >> 30; x *= 0xBF58476D1CE4E5B9ULL;
    x ^= x >> 27; x *= 0x94D049BB133111EBULL;
    x ^= x >> 31;
    return x;
}

/* SplitMix64: يُستعمل لتوليد الحالة الأولية من seed واحد */
CD_INLINE uint64_t rng_splitmix64(uint64_t *state)
{
    *state += 0x9E3779B97F4A7C15ULL;
    return rng_mix64(*state);
}

CD_INLINE uint64_t rng_rotl(uint64_t x, int k) { return (x << k) | (x >> (64 - k)); }

CD_INLINE void rng_seed(rng_t *r, uint64_t seed)
{
    uint64_t st = seed;
    for (int i = 0; i < 4; i++) r->s[i] = rng_splitmix64(&st);
}

CD_INLINE uint64_t rng_next(rng_t *r)
{
    uint64_t *s = r->s;
    uint64_t result = rng_rotl(s[1] * 5, 7) * 9;
    uint64_t t = s[1] << 17;
    s[2] ^= s[0]; s[3] ^= s[1]; s[1] ^= s[2]; s[0] ^= s[3];
    s[2] ^= t;
    s[3] = rng_rotl(s[3], 45);
    return result;
}

/* ---------- تجزئة ومجاري مستقلة ---------- */

/* hash(seed, id, tag): ثابتة وحتمية. تغيير أي مدخل يغيّر كل البتات تقريباً. */
CD_INLINE uint64_t rng_hash(uint64_t seed, uint64_t id, uint64_t tag)
{
    uint64_t h = rng_mix64(seed ^ 0x243F6A8885A308D3ULL);
    h = rng_mix64(h ^ (id  + 0x9E3779B97F4A7C15ULL));
    h = rng_mix64(h ^ (tag * 0xD1B54A32D192ED03ULL + 0xA0761D6478BD642FULL));
    return h;
}

/* مجرى مستقل لكيان: نفس (seed, id, tag) يعطي نفس المتتالية دائماً */
CD_INLINE void rng_stream(rng_t *r, uint64_t seed, uint64_t id, uint64_t tag)
{
    rng_seed(r, rng_hash(seed, id, tag));
}

/* ---------- توزيعات ---------- */

CD_INLINE uint32_t rng_u32(rng_t *r) { return (uint32_t)(rng_next(r) >> 32); }

/* منتظم في [0, 1) بدقة 53 بتاً (دقيق: لا تقريب) */
CD_INLINE double rng_uniform(rng_t *r)
{
    return (double)(rng_next(r) >> 11) * (1.0 / 9007199254740992.0);
}

/* صحيح منتظم في [0, bound) بلا انحياز (رفض العينات الزائدة). bound=0 يعطي 0 */
CD_INLINE uint64_t rng_below(rng_t *r, uint64_t bound)
{
    if (bound == 0) return 0;
    uint64_t threshold = (0 - bound) % bound;   /* 2^64 mod bound */
    for (;;) {
        uint64_t x = rng_next(r);
        if (x >= threshold) return x % bound;
    }
}

/*
 * غاوسي قياسي بطريقة Irwin-Hall: مجموع 12 قيمة منتظمة ناقص 6.
 * كل القيم مضاعفات 2^-32 فالمجموع **دقيق** في double، فالنتيجة متطابقة بالبت
 * على كل منصة. التباين = 1 تماماً، والذيل مقطوع عند ±6.
 */
CD_INLINE double rng_gauss_exact(rng_t *r)
{
    double sum = 0;
    for (int i = 0; i < 12; i++) sum += (double)rng_u32(r) * (1.0 / 4294967296.0);
    return sum - 6.0;
}

/* غاوسي قياسي بطريقة Box-Muller (ذيل كامل، لكنه يعتمد على libm) */
CD_INLINE double rng_gauss(rng_t *r)
{
    double u1 = 1.0 - rng_uniform(r);           /* في (0, 1] لتجنب log(0) */
    double u2 = rng_uniform(r);
    return sqrt(-2.0 * log(u1)) * cos(6.283185307179586476925 * u2);
}

/* ---------- كائنات عشوائية N-بُعدية ---------- */

/* اتجاه منتظم على كرة الوحدة S^(n-1). في n=1 يعطي ±1. */
CD_INLINE void rng_unit_vector(rng_t *r, cd_real *out, int n)
{
    for (;;) {
        double len2 = 0;
        for (int i = 0; i < n; i++) {
            double g = rng_gauss_exact(r);
            out[i] = (cd_real)g;
            len2 += g * g;
        }
        if (len2 > 1e-12) {
            cd_real inv = (cd_real)(1.0 / sqrt(len2));
            for (int i = 0; i < n; i++) out[i] *= inv;
            return;
        }
    }
}

/* عدد كايلي-ديكسون وحدة عشوائي منتظم على الكرة (n = بُعد الجبر) */
CD_INLINE void rng_unit_cd(rng_t *r, cd_real *out, int n)
{
    rng_unit_vector(r, out, n);
}

/* مستوى دوران عشوائي: أساس متعامد طبيعي (u, v) لمستوى منتظم الاختيار */
CD_INLINE cd_status rng_rot_plane(rng_t *r, cd_real *u, cd_real *v, int n)
{
    cd_real a[CD_MAX_DIM], b[CD_MAX_DIM];
    if (n < 2 || n > CD_MAX_DIM) return CD_ERR_DIM;
    for (int tries = 0; tries < 8; tries++) {
        rng_unit_vector(r, a, n);
        rng_unit_vector(r, b, n);
        if (vec_plane_basis(u, v, a, b, n) == CD_OK) return CD_OK;
    }
    return CD_ERR_DEGENERATE;
}

/* ---------- ضوضاء إجرائية N-بُعدية (value noise حتمية) ---------- */

/* حد البعد: الكلفة 2^n عينة لكل استدعاء */
#ifndef RNG_NOISE_MAX_DIM
#define RNG_NOISE_MAX_DIM 12
#endif

/* قيمة عقدة الشبكة في [-1, 1]: تجزئة صحيحة، فهي دقيقة وحتمية */
CD_INLINE double rng_lattice(uint64_t seed, const int64_t *ij, int n)
{
    uint64_t h = rng_mix64(seed ^ 0x452821E638D01377ULL);
    for (int k = 0; k < n; k++)
        h = rng_mix64(h ^ ((uint64_t)ij[k] * 0x9E3779B97F4A7C15ULL + (uint64_t)k + 1));
    return (double)(h >> 11) * (1.0 / 9007199254740992.0) * 2.0 - 1.0;
}

static double rng_noise_rec(uint64_t seed, int64_t *ij, const double *w, int n, int d)
{
    if (d == n) return rng_lattice(seed, ij, n);
    double a = rng_noise_rec(seed, ij, w, n, d + 1);
    ij[d] += 1;
    double b = rng_noise_rec(seed, ij, w, n, d + 1);
    ij[d] -= 1;
    return a + (b - a) * w[d];
}

/*
 * ضوضاء قيمة مستمرة في [-1, 1] عند النقطة x (n بُعداً، n <= RNG_NOISE_MAX_DIM).
 * تساوي قيمة الشبكة تماماً عند النقاط الصحيحة، وتُستكمل بين العقد بدالة
 * التنعيم 6t^5 - 15t^4 + 10t^3. تعيد CD_ERR_DIM إذا تجاوز n الحد أو كان x
 * غير منتهٍ.
 */
CD_INLINE cd_status rng_noise(uint64_t seed, const cd_real *x, int n, cd_real *out)
{
    int64_t ij[RNG_NOISE_MAX_DIM];
    double w[RNG_NOISE_MAX_DIM];
    if (n < 1 || n > RNG_NOISE_MAX_DIM) return CD_ERR_DIM;
    for (int k = 0; k < n; k++) {
        double xk = (double)x[k];
        if (!isfinite(xk) || xk > 9.0e15 || xk < -9.0e15) return CD_ERR_DIM;
        double f = floor(xk);
        ij[k] = (int64_t)f;
        double t = xk - f;
        w[k] = t * t * t * (t * (t * 6.0 - 15.0) + 10.0);
    }
    *out = (cd_real)rng_noise_rec(seed, ij, w, n, 0);
    return CD_OK;
}

#endif /* CD_RNG_H */
