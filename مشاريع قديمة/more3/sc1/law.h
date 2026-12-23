/*
 * law.h - القوانين الفيزيائية كبيانات: معاملات + شجرة تعبير + مكامل
 */
#ifndef CD_LAW_H
#define CD_LAW_H

#include "vec.h"

#ifndef LAW_MAX_NODES
#define LAW_MAX_NODES 32
#endif
#ifndef LAW_MAX_PARAMS
#define LAW_MAX_PARAMS 8
#endif
#ifndef LAW_MAX_ITER
#define LAW_MAX_ITER 100000
#endif

/* ---------- الشجرة ---------- */

typedef enum {
    LAW_CONST = 0,
    LAW_X,
    LAW_V,
    LAW_T,
    LAW_PARAM,
    LAW_ADD, LAW_SUB, LAW_NEG,
    LAW_MUL,
    LAW_DIV,
    LAW_DOT,
    LAW_CONJ,
    LAW_NORM,
    LAW_EXP,
    LAW_SIN,
    LAW_COS,
    LAW_SQRT,
    LAW_POW,
    LAW_IF
} law_op;

typedef struct {
    int op;
    int a, b, c;
    int param;
    cd_real real;
} law_node;

typedef struct {
    law_node node[LAW_MAX_NODES];
    int count;
    int root;
} law_tree;

CD_INLINE int law_arity(int op)
{
    switch (op) {
    case LAW_NEG: case LAW_CONJ: case LAW_NORM:
    case LAW_EXP: case LAW_SIN:  case LAW_COS: case LAW_SQRT: return 1;
    case LAW_ADD: case LAW_SUB:  case LAW_MUL:
    case LAW_DIV: case LAW_DOT:  case LAW_POW:               return 2;
    case LAW_IF:                                             return 3;
    default:                                                 return 0;
    }
}

CD_INLINE void law_init(law_tree *t) { t->count = 0; t->root = -1; }
CD_INLINE int law_has(const law_tree *t, int i) { return i >= 0 && i < t->count; }

CD_INLINE int law_push(law_tree *t, law_op op, int a, int b, int c,
                       int param, cd_real real)
{
    int ar = law_arity(op);
    if (t->count >= LAW_MAX_NODES) return -1;
    if (ar >= 1 && !law_has(t, a)) return -1;
    if (ar >= 2 && !law_has(t, b)) return -1;
    if (ar >= 3 && !law_has(t, c)) return -1;
    if (op == LAW_PARAM && (param < 0 || param >= LAW_MAX_PARAMS)) return -1;
    law_node *nd = &t->node[t->count];
    nd->op = op; nd->a = a; nd->b = b; nd->c = c;
    nd->param = param; nd->real = real;
    return t->count++;
}

CD_INLINE int law_const(law_tree *t, cd_real s) { return law_push(t, LAW_CONST, 0, 0, 0, 0, s); }
CD_INLINE int law_x(law_tree *t)                { return law_push(t, LAW_X, 0, 0, 0, 0, 0); }
CD_INLINE int law_v(law_tree *t)                { return law_push(t, LAW_V, 0, 0, 0, 0, 0); }
CD_INLINE int law_t(law_tree *t)                { return law_push(t, LAW_T, 0, 0, 0, 0, 0); }
CD_INLINE int law_param(law_tree *t, int i)     { return law_push(t, LAW_PARAM, 0, 0, 0, i, 0); }
CD_INLINE int law_add(law_tree *t, int a, int b){ return law_push(t, LAW_ADD, a, b, 0, 0, 0); }
CD_INLINE int law_sub(law_tree *t, int a, int b){ return law_push(t, LAW_SUB, a, b, 0, 0, 0); }
CD_INLINE int law_neg(law_tree *t, int a)       { return law_push(t, LAW_NEG, a, 0, 0, 0, 0); }
CD_INLINE int law_mul(law_tree *t, int a, int b){ return law_push(t, LAW_MUL, a, b, 0, 0, 0); }
CD_INLINE int law_conj(law_tree *t, int a)      { return law_push(t, LAW_CONJ, a, 0, 0, 0, 0); }
CD_INLINE int law_norm(law_tree *t, int a)      { return law_push(t, LAW_NORM, a, 0, 0, 0, 0); }
CD_INLINE int law_if(law_tree *t, int cond, int a, int b) { return law_push(t, LAW_IF, cond, a, b, 0, 0); }
CD_INLINE int law_div(law_tree *t, int a, int b)  { return law_push(t, LAW_DIV, a, b, 0, 0, 0); }
CD_INLINE int law_dot(law_tree *t, int a, int b)  { return law_push(t, LAW_DOT, a, b, 0, 0, 0); }
CD_INLINE int law_exp(law_tree *t, int a)         { return law_push(t, LAW_EXP, a, 0, 0, 0, 0); }
CD_INLINE int law_sin(law_tree *t, int a)         { return law_push(t, LAW_SIN, a, 0, 0, 0, 0); }
CD_INLINE int law_cos(law_tree *t, int a)         { return law_push(t, LAW_COS, a, 0, 0, 0, 0); }
CD_INLINE int law_sqrt(law_tree *t, int a)        { return law_push(t, LAW_SQRT, a, 0, 0, 0, 0); }
CD_INLINE int law_pow(law_tree *t, int a, int b)  { return law_push(t, LAW_POW, a, b, 0, 0, 0); }

CD_INLINE cd_status law_set_root(law_tree *t, int r)
{
    if (!law_has(t, r)) return CD_ERR_BAD_TREE;
    t->root = r;
    return CD_OK;
}

/* ---------- المعاملات ---------- */

typedef struct {
    cd_real v[LAW_MAX_PARAMS][CD_MAX_DIM];
    unsigned set;
} law_params;

CD_INLINE void law_params_clear(law_params *p)
{
    p->set = 0;
    for (int i = 0; i < LAW_MAX_PARAMS; i++) cd_zero(p->v[i], CD_MAX_DIM);
}

CD_INLINE cd_status law_params_set(law_params *p, int i, const cd_real *vec, int n)
{
    if (i < 0 || i >= LAW_MAX_PARAMS) return CD_ERR_INDEX;
    if (n < 1 || n > CD_MAX_DIM) return CD_ERR_DIM;
    cd_zero(p->v[i], CD_MAX_DIM);
    cd_copy(p->v[i], vec, n);
    p->set |= (1u << i);
    return CD_OK;
}

CD_INLINE cd_status law_params_set_real(law_params *p, int i, cd_real s, int n)
{
    cd_real tmp[CD_MAX_DIM];
    if (n < 1 || n > CD_MAX_DIM) return CD_ERR_DIM;
    cd_zero(tmp, n);
    tmp[0] = s;
    return law_params_set(p, i, tmp, n);
}

CD_INLINE void law_params_merge(law_params *out, const law_params *base,
                                const law_params *over)
{
    unsigned merged = base->set | over->set;
    for (int i = 0; i < LAW_MAX_PARAMS; i++) {
        if (over->set & (1u << i)) {
            if (out != over) cd_copy(out->v[i], over->v[i], CD_MAX_DIM);
        } else if (base->set & (1u << i)) {
            if (out != base) cd_copy(out->v[i], base->v[i], CD_MAX_DIM);
        } else {
            cd_zero(out->v[i], CD_MAX_DIM);
        }
    }
    out->set = merged;
}

/* ---------- التقييم والدوال المعمّمة ---------- */

CD_INLINE void cd_exp_elem(cd_real *out, const cd_real *x, int n)
{
    cd_real x0 = x[0];
    cd_real v_norm2 = (cd_real)0;
    for (int i = 1; i < n; i++) v_norm2 += x[i] * x[i];

    cd_real v_norm = (cd_real)sqrt((double)v_norm2);
    cd_real e_x0 = (cd_real)exp((double)x0);

    out[0] = e_x0 * (cd_real)cos((double)v_norm);
    cd_real sinc = (v_norm < (cd_real)1e-7)
                 ? ((cd_real)1 - v_norm2 / (cd_real)6)
                 : ((cd_real)sin((double)v_norm) / v_norm);
    cd_real scale = e_x0 * sinc;
    for (int i = 1; i < n; i++) out[i] = x[i] * scale;
}

CD_INLINE void cd_sin_elem(cd_real *out, const cd_real *x, int n)
{
    cd_real x0 = x[0];
    cd_real v_norm2 = (cd_real)0;
    for (int i = 1; i < n; i++) v_norm2 += x[i] * x[i];

    cd_real v_norm = (cd_real)sqrt((double)v_norm2);
    out[0] = (cd_real)sin((double)x0) * (cd_real)cosh((double)v_norm);

    cd_real sinhc = (v_norm < (cd_real)1e-7)
                  ? ((cd_real)1 + v_norm2 / (cd_real)6)
                  : ((cd_real)sinh((double)v_norm) / v_norm);
    cd_real scale = (cd_real)cos((double)x0) * sinhc;
    for (int i = 1; i < n; i++) out[i] = x[i] * scale;
}

CD_INLINE void cd_cos_elem(cd_real *out, const cd_real *x, int n)
{
    cd_real x0 = x[0];
    cd_real v_norm2 = (cd_real)0;
    for (int i = 1; i < n; i++) v_norm2 += x[i] * x[i];

    cd_real v_norm = (cd_real)sqrt((double)v_norm2);
    out[0] = (cd_real)cos((double)x0) * (cd_real)cosh((double)v_norm);

    cd_real sinhc = (v_norm < (cd_real)1e-7)
                  ? ((cd_real)1 + v_norm2 / (cd_real)6)
                  : ((cd_real)sinh((double)v_norm) / v_norm);
    cd_real scale = -(cd_real)sin((double)x0) * sinhc;
    for (int i = 1; i < n; i++) out[i] = x[i] * scale;
}

CD_INLINE void cd_sqrt_elem(cd_real *out, const cd_real *x, int n)
{
    cd_real x0 = x[0];
    cd_real v_norm2 = (cd_real)0;
    for (int i = 1; i < n; i++) v_norm2 += x[i] * x[i];

    cd_real v_norm = (cd_real)sqrt((double)v_norm2);
    cd_real r = (cd_real)sqrt((double)(x0 * x0 + v_norm2));

    if (r == (cd_real)0) {
        cd_zero(out, n);
        return;
    }

    cd_real sq_r = (cd_real)sqrt((double)r);
    cd_real half_theta = (cd_real)0.5 * (cd_real)atan2((double)v_norm, (double)x0);

    out[0] = sq_r * (cd_real)cos((double)half_theta);
    if (v_norm > (cd_real)0) {
        cd_real scale = sq_r * (cd_real)sin((double)half_theta) / v_norm;
        for (int i = 1; i < n; i++) out[i] = x[i] * scale;
    } else {
        for (int i = 1; i < n; i++) out[i] = (cd_real)0;
        if (x0 < (cd_real)0 && n >= 2) out[1] = sq_r;
    }
}

CD_INLINE void cd_pow_real_elem(cd_real *out, const cd_real *x, cd_real p, int n)
{
    cd_real x0 = x[0];
    cd_real v_norm2 = (cd_real)0;
    for (int i = 1; i < n; i++) v_norm2 += x[i] * x[i];

    cd_real v_norm = (cd_real)sqrt((double)v_norm2);
    cd_real r = (cd_real)sqrt((double)(x0 * x0 + v_norm2));

    if (r == (cd_real)0) {
        cd_zero(out, n);
        if (p == (cd_real)0) out[0] = (cd_real)1;
        return;
    }

    cd_real rp = (cd_real)pow((double)r, (double)p);
    cd_real theta = (cd_real)atan2((double)v_norm, (double)x0);
    cd_real p_theta = p * theta;

    out[0] = rp * (cd_real)cos((double)p_theta);
    if (v_norm > (cd_real)0) {
        cd_real scale = rp * (cd_real)sin((double)p_theta) / v_norm;
        for (int i = 1; i < n; i++) out[i] = x[i] * scale;
    } else {
        for (int i = 1; i < n; i++) out[i] = (cd_real)0;
        if (x0 < (cd_real)0 && n >= 2) out[1] = rp * (cd_real)sin((double)p_theta);
    }
}

CD_INLINE cd_status law_eval(const law_tree *t, const law_params *p, int n,
                             const cd_real *x, const cd_real *v, cd_real time,
                             cd_real *out)
{
    if (!cd_valid_dim(n)) return CD_ERR_DIM;
    if (t->root < 0 || t->root >= t->count) return CD_ERR_BAD_TREE;

    cd_real work[LAW_MAX_NODES * CD_MAX_DIM];

    for (int i = 0; i <= t->root; i++) {
        const law_node *nd = &t->node[i];
        cd_real *r = work + i * n;
        int ar = law_arity(nd->op);
        if ((ar >= 1 && (nd->a < 0 || nd->a >= i)) ||
            (ar >= 2 && (nd->b < 0 || nd->b >= i)) ||
            (ar >= 3 && (nd->c < 0 || nd->c >= i)))
            return CD_ERR_BAD_TREE;

        const cd_real *A = (ar >= 1) ? work + nd->a * n : 0;
        const cd_real *B = (ar >= 2) ? work + nd->b * n : 0;
        const cd_real *C = (ar >= 3) ? work + nd->c * n : 0;

        switch (nd->op) {
        case LAW_CONST: cd_zero(r, n); r[0] = nd->real; break;
        case LAW_X:     cd_copy(r, x, n); break;
        case LAW_V:     cd_copy(r, v, n); break;
        case LAW_T:     cd_zero(r, n); r[0] = time; break;
        case LAW_PARAM:
            if (nd->param < 0 || nd->param >= LAW_MAX_PARAMS) return CD_ERR_BAD_TREE;
            if (!(p->set & (1u << nd->param))) return CD_ERR_UNSET_PARAM;
            cd_copy(r, p->v[nd->param], n);
            break;
        case LAW_ADD:  cd_add(r, A, B, n); break;
        case LAW_SUB:  cd_sub(r, A, B, n); break;
        case LAW_NEG:  cd_neg(r, A, n); break;
        case LAW_MUL:  cd_mul(r, A, B, n); break;
        case LAW_CONJ: cd_conj(r, A, n); break;
        case LAW_NORM: cd_zero(r, n); r[0] = cd_norm(A, n); break;
        case LAW_IF:   cd_copy(r, (A[0] > (cd_real)0) ? B : C, n); break;
        case LAW_DIV: {
            cd_real binv[CD_MAX_DIM];
            cd_status dst = cd_inv_p(binv, B, n, CD_DIV_ERROR);
            if (dst != CD_OK) return dst;
            cd_mul(r, A, binv, n);
            break;
        }
        case LAW_DOT:
            cd_zero(r, n);
            r[0] = cd_dot(A, B, n);
            break;
        case LAW_EXP:
            cd_exp_elem(r, A, n);
            break;
        case LAW_SIN:
            cd_sin_elem(r, A, n);
            break;
        case LAW_COS:
            cd_cos_elem(r, A, n);
            break;
        case LAW_SQRT:
            cd_sqrt_elem(r, A, n);
            break;
        case LAW_POW:
            cd_pow_real_elem(r, A, B[0], n);
            break;
        default:       return CD_ERR_BAD_TREE;
        }
    }
    cd_copy(out, work + t->root * n, n);
    return CD_OK;
}

/* ---------- وصفات جاهزة والمكامل ---------- */

CD_INLINE cd_status law_recipe_constant(law_tree *t)
{
    law_init(t);
    return law_set_root(t, law_param(t, 0));
}

CD_INLINE cd_status law_recipe_scaled(law_tree *t)
{
    law_init(t);
    int g = law_param(t, 0), s = law_param(t, 1);
    return law_set_root(t, law_mul(t, s, g));
}

CD_INLINE cd_status law_recipe_rotational(law_tree *t)
{
    law_init(t);
    int g = law_param(t, 0), v = law_v(t);
    return law_set_root(t, law_mul(t, g, v));
}

CD_INLINE cd_status law_recipe_drag(law_tree *t)
{
    law_init(t);
    int g = law_param(t, 0), k = law_param(t, 1), v = law_v(t);
    int kv = law_mul(t, k, law_norm(t, v));
    return law_set_root(t, law_sub(t, g, law_mul(t, kv, v)));
}

CD_INLINE cd_status law_recipe_newtonian(law_tree *t)
{
    law_init(t);
    int gm = law_param(t, 0);
    int x = law_x(t);
    int nrm = law_norm(t, x);
    int nrm3 = law_pow(t, nrm, law_const(t, (cd_real)3.0));
    int denom = law_div(t, gm, nrm3);
    int term = law_mul(t, denom, x);
    return law_set_root(t, law_neg(t, term));
}

typedef struct {
    cd_real x[CD_MAX_DIM];
    cd_real v[CD_MAX_DIM];
    cd_real t;
} law_state;

CD_INLINE int law_state_finite(const law_state *s, int n)
{
    if (!isfinite((double)s->t)) return 0;
    for (int i = 0; i < n; i++)
        if (!isfinite((double)s->x[i]) || !isfinite((double)s->v[i])) return 0;
    return 1;
}

CD_INLINE cd_status law_rk4(const law_tree *tr, const law_params *p, int n,
                            law_state *s, cd_real h)
{
    cd_real k1v[CD_MAX_DIM], k2v[CD_MAX_DIM], k3v[CD_MAX_DIM], k4v[CD_MAX_DIM];
    cd_real k2x[CD_MAX_DIM], k3x[CD_MAX_DIM], k4x[CD_MAX_DIM];
    cd_real tx[CD_MAX_DIM], tv[CD_MAX_DIM];
    cd_real h2 = h / (cd_real)2;
    cd_status st;

    st = law_eval(tr, p, n, s->x, s->v, s->t, k1v);
    if (st != CD_OK) return st;

    for (int i = 0; i < n; i++) { tx[i] = s->x[i] + h2 * s->v[i]; tv[i] = s->v[i] + h2 * k1v[i]; }
    st = law_eval(tr, p, n, tx, tv, s->t + h2, k2v);
    if (st != CD_OK) return st;
    cd_copy(k2x, tv, n);

    for (int i = 0; i < n; i++) { tx[i] = s->x[i] + h2 * k2x[i]; tv[i] = s->v[i] + h2 * k2v[i]; }
    st = law_eval(tr, p, n, tx, tv, s->t + h2, k3v);
    if (st != CD_OK) return st;
    cd_copy(k3x, tv, n);

    for (int i = 0; i < n; i++) { tx[i] = s->x[i] + h * k3x[i]; tv[i] = s->v[i] + h * k3v[i]; }
    st = law_eval(tr, p, n, tx, tv, s->t + h, k4v);
    if (st != CD_OK) return st;
    cd_copy(k4x, tv, n);

    cd_real h6 = h / (cd_real)6;
    for (int i = 0; i < n; i++) {
        s->x[i] += h6 * (s->v[i] + (cd_real)2 * k2x[i] + (cd_real)2 * k3x[i] + k4x[i]);
        s->v[i] += h6 * (k1v[i] + (cd_real)2 * k2v[i] + (cd_real)2 * k3v[i] + k4v[i]);
    }
    s->t += h;
    return CD_OK;
}

/* Velocity Verlet للقوانين التي تعتمد على الموضع فقط (المحافظة).
   في قانون يعتمد على السرعة (مثل a = g*v) يُقيَّم a1 بالسرعة القديمة، فلا
   يصلح هنا: استعمل law_advance (RK4) لتلك القوانين. */
CD_INLINE cd_status law_verlet(const law_tree *tr, const law_params *p, int n,
                               law_state *s, cd_real dt)
{
    cd_real a0[CD_MAX_DIM], a1[CD_MAX_DIM];
    cd_status st;

    st = law_eval(tr, p, n, s->x, s->v, s->t, a0);
    if (st != CD_OK) return st;

    for (int i = 0; i < n; i++) {
        s->x[i] += s->v[i] * dt + (cd_real)0.5 * a0[i] * dt * dt;
    }

    st = law_eval(tr, p, n, s->x, s->v, s->t + dt, a1);
    if (st != CD_OK) return st;

    for (int i = 0; i < n; i++) {
        s->v[i] += (cd_real)0.5 * (a0[i] + a1[i]) * dt;
    }
    s->t += dt;
    return CD_OK;
}

typedef enum { LAW_MODE_FREE = 0, LAW_MODE_STRICT = 1 } law_mode;

typedef struct {
    law_mode mode;
    cd_real max_speed;
    cd_real tol;
    cd_real min_step;
} law_config;

CD_INLINE law_config law_config_free(cd_real max_speed)
{
    law_config c; c.mode = LAW_MODE_FREE; c.max_speed = max_speed;
    c.tol = 0; c.min_step = 0;
    return c;
}

CD_INLINE law_config law_config_strict(cd_real tol, cd_real min_step)
{
    law_config c; c.mode = LAW_MODE_STRICT; c.max_speed = 0;
    c.tol = tol; c.min_step = min_step;
    return c;
}

CD_INLINE cd_status law_advance(const law_tree *tr, const law_params *p, int n,
                                law_state *s, cd_real dt, const law_config *cfg)
{
    cd_status st;

    if (cfg->mode == LAW_MODE_FREE) {
        law_state nx = *s;
        st = law_rk4(tr, p, n, &nx, dt);
        if (st != CD_OK) return st;
        if (!law_state_finite(&nx, n)) return CD_ERR_NON_FINITE;
        if (cfg->max_speed > (cd_real)0) {
            cd_real sp = cd_norm(nx.v, n);
            if (sp > cfg->max_speed) cd_scale(nx.v, nx.v, cfg->max_speed / sp, n);
        }
        *s = nx;
        return CD_OK;
    }

    law_state cur = *s;
    cd_real remaining = dt, h = dt;
    long iter = 0;
    while (remaining > dt * (cd_real)1e-12) {
        if (++iter > LAW_MAX_ITER) return CD_ERR_UNSTABLE;
        if (h > remaining) h = remaining;

        law_state full = cur, half = cur;
        st = law_rk4(tr, p, n, &full, h);
        if (st == CD_OK) st = law_rk4(tr, p, n, &half, h / (cd_real)2);
        if (st == CD_OK) st = law_rk4(tr, p, n, &half, h / (cd_real)2);
        if (st != CD_OK) return st;

        int ok = law_state_finite(&full, n) && law_state_finite(&half, n);
        cd_real err = 0, scale = 1;
        if (ok) {
            for (int i = 0; i < n; i++) {
                cd_real dx = cd_abs(full.x[i] - half.x[i]);
                cd_real dv = cd_abs(full.v[i] - half.v[i]);
                if (dx > err) err = dx;
                if (dv > err) err = dv;
                if (cd_abs(half.x[i]) > scale - 1) scale = (cd_real)1 + cd_abs(half.x[i]);
                if (cd_abs(half.v[i]) > scale - 1) scale = (cd_real)1 + cd_abs(half.v[i]);
            }
        }
        if (ok && err <= cfg->tol * scale) {
            cur = half;
            remaining -= h;
            h *= (cd_real)2;
            if (h > dt) h = dt;
        } else {
            if (h <= cfg->min_step) return CD_ERR_UNSTABLE;
            h *= (cd_real)0.5;
        }
    }
    *s = cur;
    return CD_OK;
}

/* ---------- مشتق شجرة القانون (law_eval_ad) ----------
 *
 * تنبيه صريح عن الدقة: هذا ليس اشتقاقاً تلقائياً خالصاً.
 *   - العقد الجبرية (+ - * / conj dot norm if) تُشتق بقواعد دقيقة (قاعدة الجداء
 *     صحيحة لأي جداء ثنائي الخطية، ولو كان غير تجميعي).
 *   - عقد الدوال (exp sin cos sqrt pow) تُشتق بفروق مركزية (cd_fd_derivative)
 *     فدقتها نحو 1e-10 في double، ولا يُعتمد عليها في float.
 */

typedef void (*cd_elem_fn)(cd_real *out, const cd_real *x, int n);

CD_INLINE void cd_fd_derivative(cd_elem_fn fn, cd_real *r, cd_real *dr,
                              const cd_real *A, const cd_real *dA, int n)
{
    fn(r, A, n);

    cd_real da_norm = cd_norm(dA, n);
    if (da_norm == (cd_real)0) {
        cd_zero(dr, n);
        return;
    }

    cd_real scale = ((cd_real)1 + cd_norm(A, n)) / da_norm;
    cd_real h = (cd_real)1e-5 * scale;
    cd_real inv_12h = (cd_real)1 / ((cd_real)12 * h);

    cd_real x_p1[CD_MAX_DIM] = {0}, x_m1[CD_MAX_DIM] = {0};
    cd_real x_p2[CD_MAX_DIM] = {0}, x_m2[CD_MAX_DIM] = {0};
    cd_real f_p1[CD_MAX_DIM], f_m1[CD_MAX_DIM], f_p2[CD_MAX_DIM], f_m2[CD_MAX_DIM];

    for (int i = 0; i < n; i++) {
        x_p1[i] = A[i] + h * dA[i];
        x_m1[i] = A[i] - h * dA[i];
        x_p2[i] = A[i] + (cd_real)2 * h * dA[i];
        x_m2[i] = A[i] - (cd_real)2 * h * dA[i];
    }

    fn(f_p1, x_p1, n);
    fn(f_m1, x_m1, n);
    fn(f_p2, x_p2, n);
    fn(f_m2, x_m2, n);

    for (int i = 0; i < n; i++) {
        dr[i] = (-f_p2[i] + (cd_real)8 * f_p1[i] - (cd_real)8 * f_m1[i] + f_m2[i]) * inv_12h;
    }
}

CD_INLINE cd_status law_eval_ad(const law_tree *t, const law_params *p, int n,
                                const cd_real *x, const cd_real *v, cd_real time,
                                const cd_real *dx, const cd_real *dv, cd_real dt,
                                cd_real *out, cd_real *dout)
{
    if (!cd_valid_dim(n)) return CD_ERR_DIM;
    if (t->root < 0 || t->root >= t->count) return CD_ERR_BAD_TREE;

    cd_real val[LAW_MAX_NODES * CD_MAX_DIM];
    cd_real der[LAW_MAX_NODES * CD_MAX_DIM];

    for (int i = 0; i <= t->root; i++) {
        const law_node *nd = &t->node[i];
        cd_real *r  = val + i * n;
        cd_real *dr = der + i * n;
        int ar = law_arity(nd->op);

        if ((ar >= 1 && (nd->a < 0 || nd->a >= i)) ||
            (ar >= 2 && (nd->b < 0 || nd->b >= i)) ||
            (ar >= 3 && (nd->c < 0 || nd->c >= i)))
            return CD_ERR_BAD_TREE;

        const cd_real *A  = (ar >= 1) ? val + nd->a * n : 0;
        const cd_real *dA = (ar >= 1) ? der + nd->a * n : 0;
        const cd_real *B  = (ar >= 2) ? val + nd->b * n : 0;
        const cd_real *dB = (ar >= 2) ? der + nd->b * n : 0;
        const cd_real *C  = (ar >= 3) ? val + nd->c * n : 0;
        const cd_real *dC = (ar >= 3) ? der + nd->c * n : 0;

        cd_zero(dr, n);

        switch (nd->op) {
        case LAW_CONST:
            cd_zero(r, n);
            r[0] = nd->real;
            break;
        case LAW_X:
            cd_copy(r, x, n);
            if (dx) cd_copy(dr, dx, n);
            break;
        case LAW_V:
            cd_copy(r, v, n);
            if (dv) cd_copy(dr, dv, n);
            break;
        case LAW_T:
            cd_zero(r, n); r[0] = time;
            dr[0] = dt;
            break;
        case LAW_PARAM:
            if (nd->param < 0 || nd->param >= LAW_MAX_PARAMS) return CD_ERR_BAD_TREE;
            if (!(p->set & (1u << nd->param))) return CD_ERR_UNSET_PARAM;
            cd_copy(r, p->v[nd->param], n);
            break;
        case LAW_ADD:
            cd_add(r, A, B, n);
            cd_add(dr, dA, dB, n);
            break;
        case LAW_SUB:
            cd_sub(r, A, B, n);
            cd_sub(dr, dA, dB, n);
            break;
        case LAW_NEG:
            cd_neg(r, A, n);
            cd_neg(dr, dA, n);
            break;
        case LAW_MUL: {
            cd_real t1[CD_MAX_DIM], t2[CD_MAX_DIM];
            cd_mul(r, A, B, n);
            cd_mul(t1, dA, B, n);
            cd_mul(t2, A, dB, n);
            cd_add(dr, t1, t2, n);
            break;
        }
        case LAW_DIV: {
            cd_real binv[CD_MAX_DIM], t1[CD_MAX_DIM], dbinv[CD_MAX_DIM];
            cd_real term1[CD_MAX_DIM], term2[CD_MAX_DIM];
            cd_status dst = cd_inv_p(binv, B, n, CD_DIV_ERROR);
            if (dst != CD_OK) return dst;

            cd_mul(r, A, binv, n);

            /* d(B^-1) من الصيغة المباشرة B^-1 = conj(B)/|B|^2 :
                 d(B^-1) = conj(dB)/|B|^2 - 2<B,dB>/|B|^2 * B^-1
               وهي صحيحة في كل أبعاد كايلي-ديكسون. الصيغة المألوفة
               -B^-1 dB B^-1 تفترض التجميع، وهي خاطئة في 16D فما فوق. */
            cd_real nb2 = cd_norm2(B, n);
            cd_conj(t1, dB, n);
            cd_scale(t1, t1, (cd_real)1 / nb2, n);
            cd_scale(dbinv, binv, (cd_real)2 * cd_dot(B, dB, n) / nb2, n);
            cd_sub(dbinv, t1, dbinv, n);

            cd_mul(term1, dA, binv, n);
            cd_mul(term2, A, dbinv, n);
            cd_add(dr, term1, term2, n);
            break;
        }
        case LAW_DOT:
            cd_zero(r, n);
            r[0] = cd_dot(A, B, n);
            dr[0] = cd_dot(dA, B, n) + cd_dot(A, dB, n);
            break;
        case LAW_CONJ:
            cd_conj(r, A, n);
            cd_conj(dr, dA, n);
            break;
        case LAW_NORM: {
            cd_real nm = cd_norm(A, n);
            cd_zero(r, n);
            r[0] = nm;
            if (nm == (cd_real)0) return CD_ERR_DIV_ZERO;
            dr[0] = cd_dot(A, dA, n) / nm;
            break;
        }
        case LAW_EXP:
            cd_fd_derivative(cd_exp_elem, r, dr, A, dA, n);
            break;
        case LAW_SIN:
            cd_fd_derivative(cd_sin_elem, r, dr, A, dA, n);
            break;
        case LAW_COS:
            cd_fd_derivative(cd_cos_elem, r, dr, A, dA, n);
            break;
        case LAW_SQRT:
            cd_fd_derivative(cd_sqrt_elem, r, dr, A, dA, n);
            break;
        case LAW_POW: {
            cd_real p_val = B[0];
            cd_pow_real_elem(r, A, p_val, n);
            if (cd_norm(dA, n) == (cd_real)0 && dB[0] == (cd_real)0) {
                cd_zero(dr, n);
            } else {
                cd_real h = (cd_real)1e-5;
                cd_real inv_2h = (cd_real)1 / ((cd_real)2 * h);
                cd_real ap[CD_MAX_DIM], am[CD_MAX_DIM], fp[CD_MAX_DIM], fm[CD_MAX_DIM];
                for (int i = 0; i < n; i++) {
                    ap[i] = A[i] + h * dA[i];
                    am[i] = A[i] - h * dA[i];
                }
                cd_pow_real_elem(fp, ap, p_val + h * dB[0], n);
                cd_pow_real_elem(fm, am, p_val - h * dB[0], n);
                for (int i = 0; i < n; i++) dr[i] = (fp[i] - fm[i]) * inv_2h;
            }
            break;
        }
        case LAW_IF:
            if (A[0] > (cd_real)0) {
                cd_copy(r, B, n);
                cd_copy(dr, dB, n);
            } else {
                cd_copy(r, C, n);
                cd_copy(dr, dC, n);
            }
            break;
        default:
            return CD_ERR_BAD_TREE;
        }
    }

    if (out)  cd_copy(out,  val + t->root * n, n);
    if (dout) cd_copy(dout, der + t->root * n, n);
    return CD_OK;
}

#endif /* CD_LAW_H */