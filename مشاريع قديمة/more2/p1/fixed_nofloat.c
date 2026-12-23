/* Integer-only check: built with -mgeneral-regs-only -DFX_NO_FLOAT. If ANY floating-point
   instruction were needed, the compiler would refuse to build this file. It returns 0 on success. */
#include "fixed.h"

int main(void)
{
    static signed char tbl[16 * 16];
    int32_t x[16], y[16], p[16], inv[16], one[16];
    int64_t X[16], Y[16], P[16];
    int sat = 0, bad = 0;

    cd_sign_table(tbl, 16);
    for (int i = 0; i < 16; i++) {
        x[i] = (int32_t)((i * 7919 + 13) % 4001 - 2000) * 16;       /* values in about [-0.5, 0.5] */
        y[i] = (int32_t)((i * 104729 + 7) % 3001 - 1500) * 16;
        X[i] = (int64_t)x[i] << 16; Y[i] = (int64_t)y[i] << 16;      /* the same numbers as fx32 */
    }
    fx16cd_mul(p, x, y, 16, tbl, &sat);
    fx32cd_mul(P, X, Y, 16, tbl, &sat);
    for (int i = 0; i < 16; i++) {                                   /* fx16 result == fx32 result rounded */
        int32_t r = fx16_from_fx32(P[i], &sat);
        int32_t d = r > p[i] ? r - p[i] : p[i] - r;
        if (d > 1) bad++;
    }
    /* sedenion zero divisor: (e1 - e10)(e4 + e15) = 0 exactly */
    {
        int32_t a[16], b[16], z[16];
        fx16cd_zero(a, 16); fx16cd_zero(b, 16);
        a[1] = fx16_one(); a[10] = fx16_neg(fx16_one());
        b[4] = fx16_one(); b[15] = fx16_one();
        fx16cd_mul(z, a, b, 16, tbl, &sat);
        for (int i = 0; i < 16; i++) if (z[i] != 0) bad++;
    }
    /* x * x^-1 = 1 within a few units in the last place */
    if (fx16cd_inv(inv, x, 16, &sat) != CD_OK) bad++;
    fx16cd_mul(p, x, inv, 16, tbl, &sat);
    fx16cd_one(one, 16);
    for (int i = 0; i < 16; i++) { int32_t d = p[i] > one[i] ? p[i] - one[i] : one[i] - p[i]; if (d > 64) bad++; }
    return bad == 0 ? 0 : 1;
}
