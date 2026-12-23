/* Per-format test template for test_fixed.c (included twice, no include guard).
   Expects: FXTT_P, FXTT_PCD, FXTT_T, FXTT_FRAC, FXTT_MAX, FXTT_NAME ("fx16"/"fx32"). */

#define FXTT_CAT_(a, b) a##b
#define FXTT_CAT(a, b)  FXTT_CAT_(a, b)
#define FXTT_S(name)    FXTT_CAT(FXTT_P, name)
#define FXTT_A(name)    FXTT_CAT(FXTT_PCD, name)
#define FXTT_FN(name)   FXTT_CAT(FXTT_P, name)

#define LSB ((double)1.0 / (double)((uint64_t)1 << FXTT_FRAC))

/* a random raw value across (almost) the whole storage range, biased toward edges */
static FXTT_T FXTT_FN(_rand_raw)(void)
{
    uint64_t r = rnd_u64();
    int64_t v = (int64_t)r;
    switch ((r >> 60) & 7) {
    case 0: v = (int64_t)(r % 1000) - 500; break;                       /* tiny        */
    case 1: v = (int64_t)(r % ((uint64_t)1 << FXTT_FRAC)); break;       /* below 1     */
    case 2: v = FXTT_MAX - (int64_t)(r % 4); break;                     /* near max    */
    case 3: v = -(FXTT_MAX - (int64_t)(r % 4)); break;                  /* near -max   */
    default: break;                                                     /* anywhere    */
    }
    if (v > FXTT_MAX) v = FXTT_MAX;
    if (v < -FXTT_MAX) v = -FXTT_MAX;
    return (FXTT_T)v;
}

#ifdef __SIZEOF_INT128__
static void FXTT_FN(_test_scalar)(void)
{
    printf("   -- %s scalar operations against exact 128-bit references --\n", FXTT_NAME);
    int sat_ref, sat_lib;
    long mism_mul = 0, mism_div = 0, mism_add = 0, mism_sub = 0, mism_sqrt = 0, mism_sym = 0, below_min = 0;
    for (int it = 0; it < 150000; it++) {
        FXTT_T a = FXTT_FN(_rand_raw)(), b = FXTT_FN(_rand_raw)();
        int64_t e;
        FXTT_T r;
        /* mul */
        sat_ref = sat_lib = 0;
        e = ref_mul(a, b, FXTT_FRAC, FXTT_MAX, &sat_ref);
        r = FXTT_S(_mul)(a, b, &sat_lib);
        if ((int64_t)r != e || sat_ref != sat_lib) mism_mul++;
        if ((int64_t)r < -FXTT_MAX) below_min++;
        /* symmetry: (-a)*b = -(a*b), bit for bit, saturation included */
        if (FXTT_S(_mul)(FXTT_S(_neg)(a), b, NULL) != FXTT_S(_neg)(r)) mism_sym++;
        if (FXTT_S(_mul)(FXTT_S(_neg)(a), FXTT_S(_neg)(b), NULL) != r) mism_sym++;
        /* add / sub */
        sat_ref = sat_lib = 0;
        e = ref_add(a, b, FXTT_MAX, &sat_ref);
        r = FXTT_S(_add)(a, b, &sat_lib);
        if ((int64_t)r != e || sat_ref != sat_lib) mism_add++;
        sat_ref = sat_lib = 0;
        e = ref_add(a, -(int64_t)b, FXTT_MAX, &sat_ref);
        r = FXTT_S(_sub)(a, b, &sat_lib);
        if ((int64_t)r != e || sat_ref != sat_lib) mism_sub++;
        /* div */
        if (b != 0) {
            FXTT_T q;
            sat_ref = sat_lib = 0;
            e = ref_div(a, b, FXTT_FRAC, FXTT_MAX, &sat_ref);
            if (FXTT_S(_div)(&q, a, b, &sat_lib) != CD_OK || (int64_t)q != e || sat_ref != sat_lib) mism_div++;
            FXTT_T qn;
            FXTT_S(_div)(&qn, FXTT_S(_neg)(a), b, NULL);
            if (qn != FXTT_S(_neg)(q)) mism_sym++;
        }
        /* sqrt */
        if (a >= 0) {
            FXTT_T s;
            sat_ref = sat_lib = 0;
            e = ref_sqrt(a, FXTT_FRAC, FXTT_MAX, &sat_ref);
            if (FXTT_S(_sqrt)(&s, a, &sat_lib) != CD_OK || (int64_t)s != e || sat_ref != sat_lib) mism_sqrt++;
        }
    }
    snprintf(msg, sizeof msg, "%s mul equals the exact rounded product (and saturates exactly when expected) on 150000 random raw pairs (%ld mismatches)", FXTT_NAME, mism_mul);
    CHECK(mism_mul == 0, msg);
    snprintf(msg, sizeof msg, "%s add and sub equal the exact clamped sums (%ld + %ld mismatches)", FXTT_NAME, mism_add, mism_sub);
    CHECK(mism_add == 0 && mism_sub == 0, msg);
    snprintf(msg, sizeof msg, "%s div equals the exact rounded quotient (%ld mismatches)", FXTT_NAME, mism_div);
    CHECK(mism_div == 0, msg);
    snprintf(msg, sizeof msg, "%s sqrt is the correctly rounded square root (%ld mismatches)", FXTT_NAME, mism_sqrt);
    CHECK(mism_sqrt == 0, msg);
    snprintf(msg, sizeof msg, "%s rounding is an odd function: (-a)b = -(ab), (-a)(-b) = ab, (-a)/b = -(a/b), bit-exact (%ld violations)", FXTT_NAME, mism_sym);
    CHECK(mism_sym == 0, msg);
    snprintf(msg, sizeof msg, "%s never produces the most negative storage value (%ld times)", FXTT_NAME, below_min);
    CHECK(below_min == 0, msg);
}
#endif

static void FXTT_FN(_test_edges)(void)
{
    printf("   -- %s edge cases, saturation, conversions --\n", FXTT_NAME);
    int sat = 0;
    FXTT_T mx = FXTT_S(_max)(), one = FXTT_S(_one)();

    CHECK(FXTT_S(_mul)(mx, mx, &sat) == mx && sat == 1, "max * max saturates to max (no wraparound) and counts 1 saturation");
    sat = 0;
    CHECK(FXTT_S(_add)(mx, mx, &sat) == mx && sat == 1, "max + max saturates to max");
    sat = 0;
    CHECK(FXTT_S(_sub)(FXTT_S(_neg)(mx), mx, &sat) == FXTT_S(_neg)(mx) && sat == 1, "-max - max saturates to -max");
    {
        FXTT_T minraw = (FXTT_T)(-(int64_t)FXTT_MAX - 1);
        CHECK(FXTT_S(_neg)(minraw) == mx && FXTT_S(_abs)(minraw) == mx, "negating the most negative storage value gives +max, not itself");
    }
    sat = 0;
    {
        FXTT_T r = FXTT_S(_mul)(one, one, &sat);
        CHECK(r == one && sat == 0, "1 * 1 = 1 exactly, no saturation reported");
        FXTT_T q;
        CHECK(FXTT_S(_div)(&q, one, one, &sat) == CD_OK && q == one, "1 / 1 = 1");
        CHECK(FXTT_S(_div)(&q, one, 0, &sat) == CD_ERR_DIV_ZERO && q == 0, "division by zero -> CD_ERR_DIV_ZERO and 0 (no inf in fixed point)");
        FXTT_T four = (FXTT_T)(4 * (int64_t)one), s;
        CHECK(FXTT_S(_sqrt)(&s, four, &sat) == CD_OK && s == (FXTT_T)(2 * (int64_t)one), "sqrt(4) = 2 exactly");
        CHECK(FXTT_S(_sqrt)(&s, (FXTT_T)(-(int64_t)one), &sat) == CD_ERR_INDETERMINATE && s == 0, "sqrt of a negative number -> CD_ERR_INDETERMINATE");
        CHECK(FXTT_S(_sqrt)(&s, 0, &sat) == CD_OK && s == 0, "sqrt(0) = 0");
    }
    {
        FXTT_T half = (FXTT_T)((int64_t)one / 2), q;
        FXTT_S(_div)(&q, one, (FXTT_T)(2 * (int64_t)one), NULL);
        CHECK(q == half, "1 / 2 = 0.5 exactly");
    }
#ifndef FX_NO_FLOAT
    {
        long bad = 0;
        double worst = 0;
        for (int i = 0; i < 20000; i++) {
            double d = (rnd_double() * 2 - 1) * 1000.0;
            int s2 = 0;
            double back = FXTT_S(_to_double)(FXTT_S(_from_double)(d, &s2));
            double e = fabs(back - d);
            if (e > worst) worst = e;
            if (e > 0.5 * LSB + 1e-12 || s2) bad++;
        }
        snprintf(msg, sizeof msg, "%s double -> fixed -> double error <= half a unit in the last place (worst %.2e = %.2f LSB, %ld violations)",
                 FXTT_NAME, worst, worst / LSB, bad);
        CHECK(bad == 0, msg);

        sat = 0;
        CHECK(FXTT_S(_from_double)(1e300, &sat) == mx && sat == 1 && FXTT_S(_from_double)(-1e300, &sat) == FXTT_S(_neg)(mx) && sat == 2,
              "from_double saturates huge values to +-max and counts them");
        sat = 0;
        CHECK(FXTT_S(_from_double)(NAN, &sat) == 0 && sat == 1, "from_double(NaN) = 0 and counts one saturation");
        long bad_rt = 0;
        for (int i = 0; i < 20000; i++) {
            int64_t raw = (int64_t)FXTT_FN(_rand_raw)();
            if (raw > ((int64_t)1 << 52) || raw < -((int64_t)1 << 52)) continue;   /* exact in a double */
            if ((int64_t)FXTT_S(_from_double)(FXTT_S(_to_double)((FXTT_T)raw), NULL) != raw) bad_rt++;
        }
        CHECK(bad_rt == 0, "to_double then from_double returns the same raw value (exactly representable range)");
    }
#endif
}

/* exact multiplication by the sign table in double: the independent CD reference */
static void FXTT_FN(_ref_cd_mul)(double *out, const double *x, const double *y, int n)
{
    for (int k = 0; k < n; k++) out[k] = 0;
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++) out[i ^ j] += (double)cd_basis_sign(i, j, n) * x[i] * y[j];
}

static void FXTT_FN(_test_cd)(void)
{
    printf("   -- %s Cayley-Dickson arithmetic --\n", FXTT_NAME);
    static signed char tbl[CD_MAX_DIM * CD_MAX_DIM];
    static FXTT_T fx[CD_MAX_DIM], fy[CD_MAX_DIM], fp[CD_MAX_DIM], fq[CD_MAX_DIM], fz[CD_MAX_DIM];
    static double dx[CD_MAX_DIM], dy[CD_MAX_DIM], dqx[CD_MAX_DIM], dqy[CD_MAX_DIM], dref[CD_MAX_DIM], dexact[CD_MAX_DIM];
    int sat = 0;

    /* accuracy: one rounding of an exact accumulation, and the end-to-end bound */
    {
        int dims[] = {2, 4, 8, 16, 32, 64};
        for (int d = 0; d < 6; d++) {
            int n = dims[d];
            cd_sign_table(tbl, n);
            double worst_single = 0, worst_total = 0;
            for (int k = 0; k < 150; k++) {
                for (int i = 0; i < n; i++) { dx[i] = rnd_double() * 2 - 1; dy[i] = rnd_double() * 2 - 1; }
                FXTT_A(_from_double)(fx, dx, n, &sat);
                FXTT_A(_from_double)(fy, dy, n, &sat);
                FXTT_A(_to_double)(dqx, fx, n);
                FXTT_A(_to_double)(dqy, fy, n);
                FXTT_A(_mul)(fp, fx, fy, n, tbl, &sat);
                FXTT_FN(_ref_cd_mul)(dref, dqx, dqy, n);        /* exact product of the QUANTIZED inputs */
                FXTT_FN(_ref_cd_mul)(dexact, dx, dy, n);        /* product of the original inputs        */
                for (int i = 0; i < n; i++) {
                    double got = FXTT_S(_to_double)(fp[i]);
                    double e1 = fabs(got - dref[i]), e2 = fabs(got - dexact[i]);
                    if (e1 > worst_single) worst_single = e1;
                    if (e2 > worst_total) worst_total = e2;
                }
            }
            snprintf(msg, sizeof msg, "%s n=%d: error vs the exact product of the quantized inputs %.2f LSB (<= 0.5), vs the unquantized inputs %.2f LSB (<= n+1 = %d)",
                     FXTT_NAME, n, worst_single / LSB, worst_total / LSB, n + 1);
            CHECK(worst_single <= 0.5 * LSB + 1e-12 && worst_total <= (n + 1) * LSB, msg);
        }
    }

    /* spec R1.5: values in [-4, 4], n = 2..16, error at most 2^-10 (multiply and inverse) */
    {
        int dims[] = {2, 4, 8, 16};
        double worst_mul = 0, worst_inv = 0;
        for (int d = 0; d < 4; d++) {
            int n = dims[d];
            cd_sign_table(tbl, n);
            for (int k = 0; k < 300; k++) {
                for (int i = 0; i < n; i++) { dx[i] = (rnd_double() * 2 - 1) * 4; dy[i] = (rnd_double() * 2 - 1) * 4; }
                FXTT_A(_from_double)(fx, dx, n, &sat);
                FXTT_A(_from_double)(fy, dy, n, &sat);
                FXTT_A(_mul)(fp, fx, fy, n, tbl, &sat);
                FXTT_FN(_ref_cd_mul)(dexact, dx, dy, n);
                for (int i = 0; i < n; i++) {
                    double e = fabs(FXTT_S(_to_double)(fp[i]) - dexact[i]);
                    if (e > worst_mul) worst_mul = e;
                }
                double nx = 0;
                for (int i = 0; i < n; i++) nx += dx[i] * dx[i];
                if (nx < 0.5) continue;
                FXTT_A(_inv)(fq, fx, n, &sat);
                FXTT_A(_mul)(fp, fx, fq, n, tbl, &sat);
                for (int i = 0; i < n; i++) {
                    double want = (i == 0) ? 1.0 : 0.0;
                    double e = fabs(FXTT_S(_to_double)(fp[i]) - want);
                    if (e > worst_inv) worst_inv = e;
                }
            }
        }
        snprintf(msg, sizeof msg, "%s on [-4,4], n = 2..16: multiply error %.2e and x*x^-1 error %.2e, both <= 2^-10 = %.2e",
                 FXTT_NAME, worst_mul, worst_inv, 1.0 / 1024);
        CHECK(worst_mul <= 1.0 / 1024 && worst_inv <= 1.0 / 1024, msg);
    }

    /* exact algebraic identities (bit for bit) */
    {
        int dims[] = {2, 4, 8, 16, 32, 64};
        long bad_sym = 0, bad_id = 0, bad_conj = 0, bad_real = 0, bad_alias = 0, bad_left = 0, bad_norm2 = 0;
        double worst_norm = 0;
        for (int d = 0; d < 6; d++) {
            int n = dims[d];
            cd_sign_table(tbl, n);
            for (int k = 0; k < 60; k++) {
                static FXTT_T nx[CD_MAX_DIM], ny[CD_MAX_DIM], p1[CD_MAX_DIM], p2[CD_MAX_DIM], cx[CD_MAX_DIM], one[CD_MAX_DIM];
                static FXTT_T M[CD_MAX_DIM * CD_MAX_DIM];
                for (int i = 0; i < n; i++) { dx[i] = rnd_double() * 2 - 1; dy[i] = rnd_double() * 2 - 1; }
                FXTT_A(_from_double)(fx, dx, n, &sat);
                FXTT_A(_from_double)(fy, dy, n, &sat);
                FXTT_A(_neg)(nx, fx, n); FXTT_A(_neg)(ny, fy, n);
                FXTT_A(_mul)(fp, fx, fy, n, tbl, &sat);
                FXTT_A(_mul)(p1, nx, ny, n, tbl, &sat);                         /* (-x)(-y) = xy   */
                FXTT_A(_mul)(p2, fx, ny, n, tbl, &sat);                         /* x(-y) = -(xy)   */
                for (int i = 0; i < n; i++) {
                    if (p1[i] != fp[i]) bad_sym++;
                    if (p2[i] != FXTT_S(_neg)(fp[i])) bad_sym++;
                }
                FXTT_A(_one)(one, n);
                FXTT_A(_mul)(p1, one, fx, n, tbl, &sat);                        /* 1 x = x         */
                FXTT_A(_mul)(p2, fx, one, n, tbl, &sat);                        /* x 1 = x         */
                for (int i = 0; i < n; i++) if (p1[i] != fx[i] || p2[i] != fx[i]) bad_id++;
                FXTT_A(_conj)(cx, fx, n); FXTT_A(_conj)(cx, cx, n);
                for (int i = 0; i < n; i++) if (cx[i] != fx[i]) bad_conj++;
                /* x * conj(x) = (|x|^2, 0, ..., 0) EXACTLY: the imaginary parts cancel before rounding */
                FXTT_A(_conj)(cx, fx, n);
                FXTT_A(_mul)(p1, fx, cx, n, tbl, &sat);
                if (p1[0] != FXTT_A(_norm2)(fx, n, &sat) || p1[0] != FXTT_A(_dot)(fx, fx, n, &sat)) bad_norm2++;
                for (int i = 1; i < n; i++) if (p1[i] != 0) bad_real++;
                /* |x| is the correctly rounded square root of the exact sum of squares */
                {
                    double s = 0;
                    for (int i = 0; i < n; i++) { double q = FXTT_S(_to_double)(fx[i]); s += q * q; }
                    double e = fabs(FXTT_S(_to_double)(FXTT_A(_norm)(fx, n, &sat)) - sqrt(s));
                    if (e > worst_norm) worst_norm = e;
                }
                /* in-place multiplication */
                FXTT_A(_copy)(p1, fx, n);
                FXTT_A(_mul)(p1, p1, fy, n, tbl, &sat);
                for (int i = 0; i < n; i++) if (p1[i] != fp[i]) bad_alias++;
                /* the left-multiplication matrix reproduces the product bit for bit */
                FXTT_A(_left_matrix)(M, fx, n, tbl);
                FXTT_A(_mat_vec)(p2, M, fy, n, &sat);
                for (int i = 0; i < n; i++) if (p2[i] != fp[i]) bad_left++;
            }
        }
        snprintf(msg, sizeof msg, "%s (-x)(-y) = xy and x(-y) = -(xy), n = 2..64, bit-exact (%ld violations)", FXTT_NAME, bad_sym);
        CHECK(bad_sym == 0, msg);
        snprintf(msg, sizeof msg, "%s 1*x = x*1 = x exactly, and conj(conj(x)) = x (%ld + %ld violations)", FXTT_NAME, bad_id, bad_conj);
        CHECK(bad_id == 0 && bad_conj == 0, msg);
        snprintf(msg, sizeof msg, "%s x*conj(x) = (|x|^2, 0, ..., 0) exactly: real part equals norm2 and dot, imaginary parts exactly 0 (%ld + %ld violations)",
                 FXTT_NAME, bad_norm2, bad_real);
        CHECK(bad_norm2 == 0 && bad_real == 0, msg);
        snprintf(msg, sizeof msg, "%s |x| is within half a unit of the true norm (worst %.2f LSB)", FXTT_NAME, worst_norm / LSB);
        CHECK(worst_norm <= 0.5 * LSB + 1e-12, msg);
        snprintf(msg, sizeof msg, "%s output may alias an input (%ld violations)", FXTT_NAME, bad_alias);
        CHECK(bad_alias == 0, msg);
        snprintf(msg, sizeof msg, "%s left-multiplication matrix times y equals x*y bit for bit, n = 2..64 (%ld violations)", FXTT_NAME, bad_left);
        CHECK(bad_left == 0, msg);
    }

    /* the inverse is the correctly rounded inverse of the quantized input */
    {
        int dims[] = {2, 4, 8, 16, 32};
        double worst = 0;
        long zero_ok = 1;
        for (int d = 0; d < 5; d++) {
            int n = dims[d];
            for (int k = 0; k < 80; k++) {
                double s = 0;
                for (int i = 0; i < n; i++) { dx[i] = rnd_double() * 2 - 1; }
                FXTT_A(_from_double)(fx, dx, n, &sat);
                FXTT_A(_to_double)(dqx, fx, n);
                for (int i = 0; i < n; i++) s += dqx[i] * dqx[i];
                if (s < 0.25) continue;
                FXTT_A(_inv)(fq, fx, n, &sat);
                for (int i = 0; i < n; i++) {
                    double want = (i == 0 ? dqx[i] : -dqx[i]) / s;
                    double e = fabs(FXTT_S(_to_double)(fq[i]) - want);
                    if (e > worst) worst = e;
                }
            }
            FXTT_A(_zero)(fz, n);
            if (FXTT_A(_inv)(fq, fz, n, &sat) != CD_ERR_DIV_ZERO) zero_ok = 0;
            for (int i = 0; i < n; i++) if (fq[i] != 0) zero_ok = 0;
        }
        snprintf(msg, sizeof msg, "%s inverse is within half a unit of conj(x)/|x|^2 (worst %.2f LSB)", FXTT_NAME, worst / LSB);
        CHECK(worst <= 0.5 * LSB + 1e-12, msg);
        CHECK(zero_ok, "the inverse of the zero element -> CD_ERR_DIV_ZERO with a zero result");
    }

    /* zero divisors give EXACT zeros in fixed point */
    {
        cd_sign_table(tbl, 16);
        FXTT_T one = FXTT_S(_one)();
        FXTT_T a[16], b[16], z[16];
        FXTT_A(_zero)(a, 16); FXTT_A(_zero)(b, 16);
        a[1] = one; a[10] = FXTT_S(_neg)(one);
        b[4] = one; b[15] = one;
        FXTT_A(_mul)(z, a, b, 16, tbl, &sat);
        int all_zero = 1;
        for (int i = 0; i < 16; i++) if (z[i] != 0) all_zero = 0;
        CHECK(all_zero, "(e1 - e10)(e4 + e15) = 0 exactly (a zero divisor of the sedenions)");

        long pairs = 0;
        for (int nn = 8; nn <= 16; nn *= 2) {
            long ordered = 0;
            static signed char t2[256];
            cd_sign_table(t2, nn);
            for (int i = 1; i < nn; i++) for (int j = i + 1; j < nn; j++) for (int s1 = -1; s1 <= 1; s1 += 2)
            for (int k = 1; k < nn; k++) for (int l = k + 1; l < nn; l++) for (int s2 = -1; s2 <= 1; s2 += 2) {
                FXTT_A(_zero)(a, nn); FXTT_A(_zero)(b, nn);
                a[i] = one; a[j] = (s1 > 0) ? one : FXTT_S(_neg)(one);
                b[k] = one; b[l] = (s2 > 0) ? one : FXTT_S(_neg)(one);
                FXTT_A(_mul)(z, a, b, nn, t2, &sat);
                int zz = 1;
                for (int q = 0; q < nn; q++) if (z[q] != 0) zz = 0;
                if (zz) ordered++;
            }
            if (nn == 8) CHECK(ordered == 0, "8D in fixed point: no zero divisors of the searched form");
            else pairs = ordered;
        }
        snprintf(msg, sizeof msg, "16D in fixed point: %ld ordered zero-divisor pairs (e_i +- e_j)(e_k +- e_l) = 0, the same 336 as in floating point", pairs);
        CHECK(pairs == 336, msg);
    }

    /* saturation at the Cayley-Dickson level: clamps with the right sign, never wraps */
    {
        int n = 16;
        cd_sign_table(tbl, n);
        double big = (FXTT_FRAC == 16) ? 200.0 : 1.0e6;            /* products far beyond the range */
        double maxreal = FXTT_S(_to_double)(FXTT_S(_max)());
        for (int i = 0; i < n; i++) { dx[i] = (i % 3 == 0) ? -big : big; dy[i] = big; }
        sat = 0;
        FXTT_A(_from_double)(fx, dx, n, &sat);
        FXTT_A(_from_double)(fy, dy, n, &sat);
        int s0 = sat;
        FXTT_A(_mul)(fp, fx, fy, n, tbl, &sat);
        FXTT_FN(_ref_cd_mul)(dexact, dx, dy, n);
        int sign_ok = 1, in_range = 1, exact_or_clamped = 1;
        for (int i = 0; i < n; i++) {
            if ((int64_t)fp[i] < -(int64_t)FXTT_MAX) in_range = 0;   /* a symmetric range never holds the minimum */
            double got = FXTT_S(_to_double)(fp[i]);
            if (dexact[i] > maxreal) { if (fp[i] != FXTT_S(_max)()) sign_ok = 0; }
            else if (dexact[i] < -maxreal) { if (fp[i] != FXTT_S(_neg)(FXTT_S(_max)())) sign_ok = 0; }
            else if (fabs(got - dexact[i]) > (n + 1) * LSB) exact_or_clamped = 0;
        }
        snprintf(msg, sizeof msg, "%s overflow: %d components saturated, each clamped to the correct sign, none wrapped around", FXTT_NAME, sat - s0);
        CHECK(sat > s0 && sign_ok && in_range && exact_or_clamped, msg);
    }

    /* general n x n matrices: A*I = A exactly, and A*B within half a unit of the exact product */
    {
        int n = 8;
        static FXTT_T A[64], B[64], I[64], R[64];
        static double dA[64], dB[64];
        for (int i = 0; i < n * n; i++) { dA[i] = rnd_double() * 2 - 1; dB[i] = rnd_double() * 2 - 1; }
        FXTT_A(_from_double)(A, dA, n * n, &sat);
        FXTT_A(_from_double)(B, dB, n * n, &sat);
        for (int i = 0; i < n * n; i++) I[i] = 0;
        for (int i = 0; i < n; i++) I[i * n + i] = FXTT_S(_one)();
        FXTT_A(_mat_mul)(R, A, I, n, &sat);
        int same = 1;
        for (int i = 0; i < n * n; i++) if (R[i] != A[i]) same = 0;
        CHECK(same, "A * I = A exactly");
        FXTT_A(_mat_mul)(R, A, B, n, &sat);
        FXTT_A(_to_double)(dA, A, n * n); FXTT_A(_to_double)(dB, B, n * n);
        double worst = 0;
        for (int i = 0; i < n; i++) for (int j = 0; j < n; j++) {
            double s = 0;
            for (int k = 0; k < n; k++) s += dA[i * n + k] * dB[k * n + j];
            double e = fabs(FXTT_S(_to_double)(R[i * n + j]) - s);
            if (e > worst) worst = e;
        }
        snprintf(msg, sizeof msg, "%s 8x8 matrix product is within half a unit of the exact product (worst %.2f LSB)", FXTT_NAME, worst / LSB);
        CHECK(worst <= 0.5 * LSB + 1e-12, msg);
        CHECK(FXTT_A(_mat_vec)(R, A, B, 0, &sat) == CD_ERR_DIM && FXTT_A(_mat_mul)(R, A, B, CD_MAX_DIM + 1, &sat) == CD_ERR_DIM,
              "matrix routines reject n = 0 and n > CD_MAX_DIM with CD_ERR_DIM");
    }
    CHECK(FXTT_A(_mul)(fp, fx, fy, 3, tbl, &sat) == CD_ERR_DIM && FXTT_A(_inv)(fp, fx, 5, &sat) == CD_ERR_DIM,
          "n = 3 and n = 5 are rejected with CD_ERR_DIM");
}

#undef LSB
#undef FXTT_CAT_
#undef FXTT_CAT
#undef FXTT_S
#undef FXTT_A
#undef FXTT_FN
