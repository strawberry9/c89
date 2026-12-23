/* expr.c - expressions: parsing, type checking and constant folding.
 *
 * Trees leave this file fully typed, with every conversion explicit, so
 * the code generator never applies language rules.  Constant operands are
 * folded as nodes are built; an integer constant expression is simply one
 * that came out as N_NUM. */
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "cc.h"

Token *tok;
Func *cur_func;
int unevaluated;

static Node *unary(void);
static Node *cast_expr(void);
static Node *conditional(void);
static int is_lvalue(const Node *n);

/* ---- node construction ---- */

Node *new_node(int kind, Type *type, Token *t)
{
    Node *n;

    n = xalloc(sizeof *n);
    n->kind = kind;
    n->type = type;
    n->tok = t;
    return n;
}

/* Reduce v to the range of integer (or pointer) type t. */
long wrap(long v, const Type *t)
{
    switch (t->kind) {
    case T_CHAR:
    case T_SCHAR: return (signed char)v;
    case T_UCHAR: return (unsigned char)v;
    case T_SHORT: return (short)v;
    case T_USHORT: return (unsigned short)v;
    case T_INT: return (int)v;
    case T_UINT: return (long)(unsigned)v;
    }
    return v;
}

Node *new_num(long v, Type *type, Token *t)
{
    Node *n;

    n = new_node(N_NUM, type, t);
    n->num = wrap(v, type);
    return n;
}

static Node *new_fnum(long double v, Type *type, Token *t)
{
    Node *n;
    volatile float f;
    volatile double d;

    n = new_node(N_FNUM, type, t);
    if (type->kind == T_FLOAT) {
        f = (float)v;
        n->fnum = f;
    } else if (type->kind == T_DOUBLE) {
        d = (double)v;
        n->fnum = d;
    } else {
        n->fnum = v;
    }
    return n;
}

Node *new_var(Sym *s, Token *t)
{
    Node *n;

    n = new_node(N_VAR, s->type, t);
    n->sym = s;
    if (!unevaluated)
        s->referenced = 1;
    return n;
}

static Node *bad(Token *t)
{
    return new_num(0, ty_int, t);
}

static int is_const(const Node *n)
{
    return n->kind == N_NUM || n->kind == N_FNUM;
}

static int is_null(const Node *n)
{
    return n->kind == N_NUM && n->num == 0
        && (is_integer(n->type)
            || (n->type->kind == T_PTR && n->type->base->kind == T_VOID
                && !n->type->base->quals));
}

/* Address of an lvalue as symbol + offset; sym is NULL for absolutes. */
static int const_lval(Node *n, Sym **sym, long *off)
{
    switch (n->kind) {
    case N_VAR:
        if (n->sym->is_local)
            return 0;
        *sym = n->sym;
        *off = 0;
        return 1;
    case N_DEREF:
        return const_addr(n->a, sym, off);
    case N_MEMBER:
        if (!const_lval(n->a, sym, off))
            return 0;
        *off += n->mem->offset;
        return 1;
    }
    return 0;
}

int const_addr(Node *n, Sym **sym, long *off)
{
    switch (n->kind) {
    case N_NUM:
        *sym = NULL;
        *off = n->num;
        return 1;
    case N_ADDR:
        return const_lval(n->a, sym, off);
    case N_CAST:
        return !is_floating(n->a->type) && type_size(n->type) == 8
            && type_size(n->a->type) == 8 && const_addr(n->a, sym, off);
    case N_ADD:
        if (type_size(n->type) != 8)
            return 0;
        if (n->b->kind == N_NUM && const_addr(n->a, sym, off)) {
            *off += n->b->num;
            return 1;
        }
        if (n->a->kind == N_NUM && const_addr(n->b, sym, off)) {
            *off += n->a->num;
            return 1;
        }
        return 0;
    case N_SUB:
        if (type_size(n->type) == 8 && n->b->kind == N_NUM
            && const_addr(n->a, sym, off)) {
            *off -= n->b->num;
            return 1;
        }
    }
    return 0;
}

/* The address of n as a pointer of type `type`. */
static Node *new_addr(Node *n, Type *type, Token *t)
{
    Node *r;
    Sym *s;
    long off;

    if (const_lval(n, &s, &off) && !s)
        return new_num(off, type, t);
    r = new_node(N_ADDR, type, t);
    r->a = n;
    return r;
}

Node *decay(Node *n)
{
    Node *r;

    if (n->type->kind == T_ARRAY) {
        if (!is_lvalue(n))
            error_at(n->tok, "use of an array that is not an lvalue");
        return new_addr(n, ptr_to(n->type->base), n->tok);
    }
    if (n->type->kind == T_FUNC)
        return new_addr(n, ptr_to(n->type), n->tok);
    if (is_record(n->type) && !is_complete(n->type)) {
        error_at(n->tok, "use of incomplete type '%s'", type_name(n->type));
        return bad(n->tok);
    }
    if (n->type->quals) {
        r = xalloc(sizeof *r);
        *r = *n;
        r->type = unqual(n->type);
        return r;
    }
    return n;
}

static Node *force_cast(Node *n, Type *type, Token *t)
{
    Node *r;

    r = new_node(N_CAST, type, t);
    r->a = n;
    return r;
}

/* Convert the value n; never fails, constraints are checked by callers. */
Node *new_cast(Node *n, Type *type, Token *t)
{
    Node *r;
    long double f;

    type = unqual(type);
    if (type->kind == T_VOID)
        return force_cast(n, type, t);
    if (n->kind == N_NUM) {
        if (!is_floating(type))
            r = new_num(n->num, type, t);
        else if (n->type->kind == T_ULONG)
            r = new_fnum((long double)(unsigned long)n->num, type, t);
        else
            r = new_fnum((long double)n->num, type, t);
        r->overflow = n->overflow;
        return r;
    }
    if (n->kind == N_FNUM) {
        f = n->fnum;
        if (is_floating(type)) {
            r = new_fnum(f, type, t);
            r->overflow = n->overflow;
            return r;
        }
        if (f > -9223372036854775809.0L && f < 9223372036854775808.0L)
            return new_num((long)f, type, t);
        if (type->kind == T_ULONG && f > 0 && f < 18446744073709551616.0L)
            return new_num((long)(unsigned long)f, type, t);
    }
    if (type->kind == n->type->kind && type->kind <= T_LDOUBLE)
        return n;
    if (type->kind == T_PTR && n->type->kind == T_PTR) {
        r = xalloc(sizeof *r);
        *r = *n;
        r->type = type;
        return r;
    }
    if (is_record(type))
        return n;
    return force_cast(n, type, t);
}

static Node *promote(Node *n)
{
    n = decay(n);
    if (n->kind == N_MEMBER && n->mem->is_bits && n->mem->bit_width < 32)
        return new_cast(n, ty_int, n->tok);
    if (is_integer(n->type))
        return new_cast(n, promoted(n->type), n->tok);
    return n;
}

static Type *usual_type(Type *a, Type *b)
{
    int k;

    /* after promotion the rank order is the enumeration order */
    k = a->kind > b->kind ? a->kind : b->kind;
    return ty_basic[k];
}

static void usual_conv(Node **a, Node **b)
{
    Type *t;

    *a = promote(*a);
    *b = promote(*b);
    t = usual_type((*a)->type, (*b)->type);
    *a = new_cast(*a, t, (*a)->tok);
    *b = new_cast(*b, t, (*b)->tok);
}

/* ---- folding ---- */

static Node *fold_int(int kind, Node *a, Node *b, Type *type, Token *t)
{
    unsigned long x, y;
    long p, q, r;
    int uns, size, over;
    Node *n;

    p = a->num;
    q = b->num;
    x = (unsigned long)p;
    y = (unsigned long)q;
    r = 0;
    uns = is_unsigned(a->type);
    size = (int)type_size(a->type);
    over = 0;
    switch (kind) {
    case N_ADD:
        r = (long)(x + y);
        over = ((p ^ r) & (q ^ r)) < 0;
        break;
    case N_SUB:
        r = (long)(x - y);
        over = ((p ^ q) & (p ^ r)) < 0;
        break;
    case N_MUL:
        r = (long)(x * y);
        over = !uns && p != 0
            && ((p == -1 && q == r && q < 0) || (p != -1 && r / p != q));
        break;
    case N_DIV:
    case N_MOD:
        if (q == 0) {
            warn_at(t, "division by zero");
            return NULL;
        }
        if (uns)
            r = (long)(kind == N_DIV ? x / y : x % y);
        else if (q == -1) {
            r = kind == N_DIV ? (long)-x : 0;
            over = p < 0 && wrap(r, type) == p;
        } else
            r = kind == N_DIV ? p / q : p % q;
        break;
    case N_SHL:
    case N_SHR:
        if (q < 0 || q >= size * 8) {
            warn_at(t, "shift count out of range");
            return NULL;
        }
        if (kind == N_SHL)
            r = (long)(x << q);
        else
            r = uns ? (long)(x >> q) : p >> q;
        break;
    case N_AND: r = p & q; break;
    case N_OR: r = p | q; break;
    case N_XOR: r = p ^ q; break;
    case N_LT: r = uns ? x < y : p < q; break;
    case N_LE: r = uns ? x <= y : p <= q; break;
    case N_EQ: r = p == q; break;
    case N_NE: r = p != q; break;
    }
    n = new_num(r, type, t);
    if (kind <= N_SUB && !uns)
        n->overflow = over || (kind != N_DIV && kind != N_MOD
                               && n->num != r);
    if (uns)
        n->overflow = 0;
    n->overflow |= a->overflow | b->overflow;
    return n;
}

static Node *fold_float(int kind, Node *a, Node *b, Type *type, Token *t)
{
    long double x, y;
    volatile double p, q, r;

    x = a->fnum;
    y = b->fnum;
    switch (kind) {
    case N_LT: return new_num(x < y, type, t);
    case N_LE: return new_num(x <= y, type, t);
    case N_EQ: return new_num(x == y, type, t);
    case N_NE: return new_num(x != y, type, t);
    }
    if (type->kind == T_LDOUBLE) {
        switch (kind) {
        case N_ADD: return new_fnum(x + y, type, t);
        case N_SUB: return new_fnum(x - y, type, t);
        case N_MUL: return new_fnum(x * y, type, t);
        }
        return new_fnum(x / y, type, t);
    }
    /* compute in double to avoid rounding twice */
    p = (double)x;
    q = (double)y;
    switch (kind) {
    case N_ADD: r = p + q; break;
    case N_SUB: r = p - q; break;
    case N_MUL: r = p * q; break;
    default: r = p / q; break;
    }
    return new_fnum((long double)r, type, t);
}

static Node *make_binary(int kind, Node *a, Node *b, Type *type, Token *t)
{
    Node *n;

    if (a->kind == N_NUM && b->kind == N_NUM) {
        n = fold_int(kind, a, b, type, t);
        if (n)
            return n;
    }
    if (a->kind == N_FNUM && b->kind == N_FNUM)
        return fold_float(kind, a, b, type, t);
    n = new_node(kind, type, t);
    n->a = a;
    n->b = b;
    return n;
}

/* ---- operators ---- */

static const char *op_text(const Token *t)
{
    return t->name->s;
}

static Node *bad_operands(Node *a, Node *b, Token *t)
{
    error_at(t, "invalid operands to '%s' ('%s' and '%s')", op_text(t),
             type_name(a->type), type_name(b->type));
    return bad(t);
}

/* ptr + i, or ptr - i when negate is set */
static Node *ptr_add(Node *p, Node *i, int negate, Token *t)
{
    long size;
    Node *n;

    if (p->type->base->kind == T_FUNC || !is_complete(p->type->base)) {
        error_at(t, "arithmetic on a pointer to '%s'",
                 type_name(p->type->base));
        return bad(t);
    }
    size = type_size(p->type->base);
    i = new_cast(promote(i), ty_long, t);
    i = make_binary(N_MUL, i, new_num(size, ty_long, t), ty_long, t);
    if (negate && i->kind == N_NUM) {
        i = new_num((long)-(unsigned long)i->num, ty_long, t);
        negate = 0;
    }
    i->overflow = 0;
    if (!negate && i->kind == N_NUM && p->kind == N_ADD
        && p->b->kind == N_NUM) {
        i = new_num(i->num + p->b->num, ty_long, t);
        n = new_node(N_ADD, p->type, t);
        n->a = p->a;
        n->b = i;
        return n;
    }
    n = make_binary(negate ? N_SUB : N_ADD, p, i, p->type, t);
    n->overflow = 0;
    return n;
}

static Type *merge_quals(Type *a, Type *b)
{
    return qualified(a, b->quals);
}

/* Convert two pointers (or a pointer and null) to a common type.  Returns
 * NULL if the types do not go together. */
static Type *common_ptr(Node *a, Node *b, int merge)
{
    Type *p, *q;

    if (a->type->kind == T_PTR && is_null(b))
        return a->type;
    if (b->type->kind == T_PTR && is_null(a))
        return b->type;
    if (a->type->kind != T_PTR || b->type->kind != T_PTR)
        return NULL;
    p = a->type->base;
    q = b->type->base;
    if (p->kind != q->kind && (p->kind == T_VOID || q->kind == T_VOID)) {
        if (p->kind == T_FUNC || q->kind == T_FUNC)
            return NULL;
        return ptr_to(p->kind == T_VOID ? merge_quals(p, q)
                      : merge_quals(q, p));
    }
    if (!compatible(unqual(p), unqual(q)))
        return NULL;
    if (!merge)
        return a->type;
    return ptr_to(merge_quals(qualified(composite(unqual(p), unqual(q)),
                                        p->quals), q));
}

Node *new_binary(int kind, Node *a, Node *b, Token *t)
{
    Type *ty;
    long size;
    int ap, bp;

    a = decay(a);
    b = decay(b);
    ap = a->type->kind == T_PTR;
    bp = b->type->kind == T_PTR;
    switch (kind) {
    case N_ANDAND:
    case N_OROR:
        if (!is_scalar(a->type) || !is_scalar(b->type))
            return bad_operands(a, b, t);
        if (is_const(a)) {
            int v;

            v = a->kind == N_NUM ? a->num != 0 : a->fnum != 0;
            if (v == (kind == N_OROR))
                return new_num(v, ty_int, t);
            if (is_const(b))
                return new_num(b->kind == N_NUM ? b->num != 0
                               : b->fnum != 0, ty_int, t);
        }
        break;
    case N_ADD:
        if (ap && is_integer(b->type))
            return ptr_add(a, b, 0, t);
        if (bp && is_integer(a->type))
            return ptr_add(b, a, 0, t);
        goto arith;
    case N_SUB:
        if (ap && is_integer(b->type))
            return ptr_add(a, b, 1, t);
        if (ap && bp) {
            if (!compatible(unqual(a->type->base), unqual(b->type->base)))
                return bad_operands(a, b, t);
            size = type_size(a->type->base);
            if (!is_complete(a->type->base) || size == 0
                || a->type->base->kind == T_FUNC) {
                error_at(t, "arithmetic on a pointer to '%s'",
                         type_name(a->type->base));
                return bad(t);
            }
            a = make_binary(N_SUB, a, b, ty_long, t);
            return size == 1 ? a
                : make_binary(N_DIV, a, new_num(size, ty_long, t),
                              ty_long, t);
        }
        goto arith;
    case N_MUL:
    case N_DIV:
    arith:
        if (!is_arith(a->type) || !is_arith(b->type))
            return bad_operands(a, b, t);
        usual_conv(&a, &b);
        return make_binary(kind, a, b, a->type, t);
    case N_MOD:
    case N_AND:
    case N_OR:
    case N_XOR:
        if (!is_integer(a->type) || !is_integer(b->type))
            return bad_operands(a, b, t);
        usual_conv(&a, &b);
        return make_binary(kind, a, b, a->type, t);
    case N_SHL:
    case N_SHR:
        if (!is_integer(a->type) || !is_integer(b->type))
            return bad_operands(a, b, t);
        a = promote(a);
        b = promote(b);
        return make_binary(kind, a, b, a->type, t);
    case N_LT:
    case N_LE:
    case N_EQ:
    case N_NE:
        if (is_arith(a->type) && is_arith(b->type)) {
            usual_conv(&a, &b);
            return make_binary(kind, a, b, ty_int, t);
        }
        if (kind == N_LT || kind == N_LE)
            ty = ap && bp && a->type->base->kind != T_FUNC
                && compatible(unqual(a->type->base), unqual(b->type->base))
                ? a->type : NULL;
        else
            ty = common_ptr(a, b, 0);
        if (!ty)
            return bad_operands(a, b, t);
        a = new_cast(a, ty, t);
        b = new_cast(b, ty, t);
        break;
    }
    return make_binary(kind, a, b, ty_int, t);
}

/* Convert n as if by assignment to an object of type `to`. */
Node *assign_conv(Node *n, Type *to, Token *t, const char *what)
{
    Type *from, *p, *q;

    n = decay(n);
    from = n->type;
    if (is_arith(to) && is_arith(from))
        return new_cast(n, to, t);
    if (is_record(to) && compatible(unqual(to), from))
        return n;
    if (to->kind == T_PTR) {
        if (is_null(n))
            return new_cast(n, to, t);
        if (from->kind == T_PTR) {
            p = to->base;
            q = from->base;
            if (((p->kind == T_VOID && q->kind != T_FUNC)
                 || (q->kind == T_VOID && p->kind != T_FUNC)
                 || compatible(unqual(p), unqual(q)))) {
                if (q->quals & ~p->quals)
                    error_at(t, "%s discards qualifiers ('%s' to '%s')",
                             what, type_name(from), type_name(to));
                return new_cast(n, to, t);
            }
        }
    }
    error_at(t, "incompatible types in %s ('%s' to '%s')", what,
             type_name(from), type_name(to));
    return is_scalar(to) ? new_num(0, is_integer(to) ? to : ty_int, t) : n;
}

static int is_lvalue(const Node *n)
{
    if (n->kind == N_MEMBER)
        return is_lvalue(n->a);
    return (n->kind == N_VAR || n->kind == N_DEREF)
        && n->type->kind != T_FUNC;
}

static int modifiable(Node *n, Token *t)
{
    if (!is_lvalue(n) || n->type->kind == T_ARRAY || !is_complete(n->type)) {
        error_at(t, "operand of '%s' is not a modifiable lvalue",
                 op_text(t));
        return 0;
    }
    if ((n->type->quals & Q_CONST)
        || (is_record(n->type) && n->type->rec->has_const)) {
        error_at(t, "'%s' modifies a const object", op_text(t));
        return 0;
    }
    return 1;
}

static Node *comma(Node *a, Node *b)
{
    Node *n;

    n = new_node(N_COMMA, b->type, b->tok);
    n->a = a;
    n->b = b;
    return n;
}

Node *new_store(Node *lhs, Node *rhs, Token *t)
{
    Node *n;

    n = new_node(N_ASSIGN, unqual(lhs->type), t);
    n->a = lhs;
    n->b = rhs;
    return n;
}

static int is_plain(const Node *n)
{
    while (n->kind == N_MEMBER)
        n = n->a;
    return n->kind == N_VAR;
}

static Node *new_deref(Node *p, Token *t)
{
    Node *n;

    n = new_node(N_DEREF, p->type->base, t);
    n->a = p;
    return n;
}

static Node *new_member(Node *rec, Member *m, Token *t)
{
    Node *n;

    n = new_node(N_MEMBER, qualified(m->type, rec->type->quals), t);
    n->a = rec;
    n->mem = m;
    return n;
}

/* Make an lvalue that can be used twice.  *pre gets a node to be evaluated
 * first, or NULL. */
static Node *reusable(Node *n, Node **pre)
{
    Sym *tmp;
    Node *base, *r;

    *pre = NULL;
    if (is_plain(n))
        return n;
    if (n->kind == N_MEMBER) {
        base = reusable(n->a, pre);
        r = new_node(N_MEMBER, n->type, n->tok);
        r->a = base;
        r->mem = n->mem;
        return r;
    }
    tmp = new_temp(n->a->type);
    *pre = new_store(new_var(tmp, n->tok), n->a, n->tok);
    r = new_node(N_DEREF, n->type, n->tok);
    r->a = new_var(tmp, n->tok);
    return r;
}

static Node *op_assign(int kind, Node *lhs, Node *rhs, Token *t)
{
    Node *pre, *val;

    if (!modifiable(lhs, t))
        return bad(t);
    lhs = reusable(lhs, &pre);
    val = new_binary(kind, lhs, rhs, t);
    val = new_store(lhs, assign_conv(val, lhs->type, t, "assignment"), t);
    return pre ? comma(pre, val) : val;
}

static Node *post_inc(int kind, Node *lhs, Token *t)
{
    Node *pre, *val, *r, *one;
    Sym *old;

    one = new_num(1, ty_int, t);
    if (!modifiable(lhs, t))
        return bad(t);
    if (!is_scalar(lhs->type)) {
        error_at(t, "invalid operand of '%s'", op_text(t));
        return bad(t);
    }
    r = op_assign(kind, lhs, one, t);
    lhs = reusable(lhs, &pre);
    old = new_temp(unqual(lhs->type));
    val = assign_conv(new_binary(kind, new_var(old, t), one, t),
                      lhs->type, t, "assignment");
    val = comma(new_store(lhs, val, t), new_var(old, t));
    val = comma(new_store(new_var(old, t), decay(lhs), t), val);
    if (pre)
        val = comma(pre, val);
    val->unused = r;
    return val;
}

Node *discard(Node *n)
{
    Node *r;

    if (n->unused)
        return n->unused;
    if (n->kind == N_CAST)
        return discard(n->a);
    if (n->kind == N_COMMA) {
        r = comma(n->a, discard(n->b));
        return r;
    }
    return n;
}

/* ---- primary expressions ---- */

static Node *float_literal(Token *t)
{
    const char *s, *p;
    int digits, over;
    long double v;
    double d;
    Type *ty;

    s = p = t->name->s;
    digits = 0;
    for (; *p >= '0' && *p <= '9'; p++)
        digits++;
    if (*p == '.')
        for (p++; *p >= '0' && *p <= '9'; p++)
            digits++;
    if (digits && (*p == 'e' || *p == 'E')) {
        p++;
        if (*p == '+' || *p == '-')
            p++;
        digits = 0;
        for (; *p >= '0' && *p <= '9'; p++)
            digits++;
    }
    ty = ty_double;
    if (*p == 'f' || *p == 'F') {
        ty = ty_float;
        p++;
    } else if (*p == 'l' || *p == 'L') {
        ty = ty_ldouble;
        p++;
    }
    if (!digits || *p) {
        error_at(t, "invalid number '%s'", s);
        return bad(t);
    }
    v = 0;
    if (ty == ty_ldouble) {
        sscanf(s, "%Lf", &v);
        over = v > LDBL_MAX;
    } else {
        d = strtod(s, NULL);
        v = d;
        /* halfway between FLT_MAX and the next power of two */
        over = d == HUGE_VAL
            || (ty == ty_float && d >= 3.40282356779733661637e38);
    }
    if (over)
        error_at(t, "floating constant '%s' is out of range", s);
    return new_fnum(v, ty, t);
}

static Node *number(Token *t)
{
    const char *s;
    unsigned long v;
    int kind, hex;

    s = t->name->s;
    hex = s[0] == '0' && (s[1] == 'x' || s[1] == 'X');
    if (strchr(s, '.') || (!hex && (strchr(s, 'e') || strchr(s, 'E'))))
        return float_literal(t);
    kind = int_literal(t, &v, 0);
    return new_num((long)v, ty_basic[kind], t);
}

Type *string_type(Token *t, Data *d)
{
    const char *s;
    int wide, size;
    unsigned long c;
    long n;
    int i;
    char b[4];

    wide = t->name->s[0] == 'L';
    size = wide ? 4 : 1;
    n = 0;
    do {
        s = tok->name->s;
        if ((*s == 'L') != wide)
            error_at(tok, "concatenation of wide and narrow strings");
        s += (*s == 'L') + 1;
        while (*s != '"') {
            c = char_escape(&s, tok, wide);
            for (i = 0; i < size; i++)
                b[i] = (char)(c >> (i * 8) & 255);
            data_put(d, n++ * size, b, size);
        }
        tok = tok->next;
    } while (tok->kind == TK_STR);
    memset(b, 0, sizeof b);
    data_put(d, n++ * size, b, size);
    return array_of(wide ? ty_wchar : ty_char, n);
}

static Node *string(void)
{
    Sym *s;
    Data *d;
    Token *t;

    t = tok;
    d = xalloc(sizeof *d);
    s = new_static(string_type(t, d), ".Lstr");
    s->is_string = 1;
    s->data = d;
    s->defined = 1;
    return new_var(s, t);
}

/* An expression that designates a va_list object, as a pointer to it. */
static Node *va_operand(void)
{
    Node *n;
    Type *want;

    n = decay(assignment());
    want = lookup(intern_str("__builtin_va_list"))->type->base;
    if (n->type->kind != T_PTR
        || !compatible(unqual(n->type->base), want))
        error_at(n->tok, "operand is not a va_list");
    return n;
}

static Node *primary(void)
{
    Token *t;
    Node *n;
    Sym *s;
    Type *ty;

    t = tok;
    switch (t->kind) {
    case TK_NUM:
        tok = t->next;
        return number(t);
    case TK_CHAR:
        tok = t->next;
        if (t->name->s[0] == 'L')
            return new_num(char_literal(t), ty_wchar, t);
        return new_num(char_literal(t), ty_int, t);
    case TK_STR:
        return string();
    case TK_OTHER:
        fatal_at(t, "stray '%s' in program", t->name->s);
    }
    switch (t->id) {
    case P_LPAREN:
        tok = t->next;
        n = expression();
        expect(P_RPAREN);
        return n;
    case K_HUGE_VAL:
        tok = t->next;
        expect(P_LPAREN);
        expect(P_RPAREN);
        n = new_node(N_FNUM, ty_double, t);
        n->fnum = HUGE_VAL;
        return n;
    case K_VA_START:
        tok = t->next;
        expect(P_LPAREN);
        n = new_node(N_VASTART, ty_void, t);
        n->a = va_operand();
        expect(P_COMMA);
        assignment();
        expect(P_RPAREN);
        if (!cur_func || !cur_func->sym->type->variadic)
            error_at(t, "va_start in a function without '...'");
        return n;
    case K_VA_END:
        tok = t->next;
        expect(P_LPAREN);
        n = new_cast(va_operand(), ty_void, t);
        expect(P_RPAREN);
        return n;
    case K_VA_ARG:
        tok = t->next;
        expect(P_LPAREN);
        n = va_operand();
        expect(P_COMMA);
        ty = type_name_decl();
        expect(P_RPAREN);
        if (!is_complete(ty) || ty->kind == T_FUNC) {
            error_at(t, "va_arg with invalid type '%s'", type_name(ty));
            return bad(t);
        }
        if (is_arith(ty) && arg_promoted(ty)->kind != ty->kind)
            warn_at(t, "'%s' is promoted when passed through '...'",
                    type_name(ty));
        s = is_record(ty) ? new_temp(unqual(ty)) : NULL;
        {
            Node *v;

            v = new_node(N_VAARG, ptr_to(ty), t);
            v->a = n;
            v->sym = s;
            n = new_deref(v, t);
        }
        /* the result is a value, not an lvalue */
        return is_scalar(ty) ? force_cast(decay(n), unqual(ty), t) : n;
    }
    if (t->kind != TK_IDENT || t->id >= K_AUTO)
        fatal_at(t, "expected an expression before '%s'",
                 t->kind == TK_EOF ? "end of file" : t->name->s);
    tok = t->next;
    s = lookup(t->name);
    if (!s) {
        if (tok->id == P_LPAREN && cur_func) {
            s = implicit_function(t);
        } else {
            error_at(t, "'%s' undeclared", t->name->s);
            if (!cur_func)
                return bad(t);
            s = new_temp(ty_int);
        }
    }
    if (s->kind == S_TYPEDEF)
        fatal_at(t, "unexpected type name '%s'", t->name->s);
    if (s->kind == S_ENUMCONST)
        return new_num(s->value, ty_int, t);
    return new_var(s, t);
}

/* ---- postfix and unary ---- */

static Node *call(Node *fn, Token *t)
{
    Node *n, *arg, **end;
    Type *ft, *ty;
    Param *p;
    int count;

    fn = decay(fn);
    if (fn->type->kind != T_PTR || fn->type->base->kind != T_FUNC)
        fatal_at(t, "called object is not a function");
    ft = fn->type->base;
    ty = unqual(ft->base);
    if (ty->kind != T_VOID && !is_complete(ty)) {
        error_at(t, "function returns incomplete type '%s'", type_name(ty));
        ty = ty_int;
    }
    n = new_node(N_CALL, ty, t);
    n->a = fn;
    end = &n->b;
    p = ft->params;
    count = 0;
    if (tok->id != P_RPAREN) {
        do {
            t = tok;
            arg = decay(assignment());
            count++;
            if (!ft->oldstyle && p) {
                arg = assign_conv(arg, p->type, t, "argument passing");
                p = p->next;
            } else {
                if (!ft->oldstyle && !ft->variadic) {
                    error_at(t, "too many arguments to function");
                    p = NULL;
                    ft = new_type(T_FUNC, ty);
                    ft->oldstyle = 1;
                }
                if (!is_scalar(arg->type) && !is_record(arg->type)) {
                    error_at(t, "invalid argument of type '%s'",
                             type_name(arg->type));
                    arg = bad(t);
                }
                if (is_arith(arg->type)) {
                    arg = promote(arg);
                    arg = new_cast(arg, arg_promoted(arg->type), t);
                }
            }
            *end = arg;
            end = &arg->next;
        } while (accept(P_COMMA));
    }
    if (!ft->oldstyle && p)
        error_at(tok, "too few arguments to function");
    expect(P_RPAREN);
    if (is_record(ty))
        n->sym = new_temp(ty);
    return n;
}

static Node *member(Node *n, Token *op)
{
    Member *m;
    Token *name;

    name = tok;
    if (name->kind != TK_IDENT)
        fatal_at(name, "expected a member name");
    tok = name->next;
    if (op->id == P_ARROW) {
        n = decay(n);
        if (n->type->kind != T_PTR || !is_record(n->type->base)) {
            error_at(op, "left operand of '->' has type '%s'",
                     type_name(n->type));
            return bad(op);
        }
        n = new_deref(n, op);
    } else if (!is_record(n->type)) {
        error_at(op, "left operand of '.' has type '%s'",
                 type_name(n->type));
        return bad(op);
    }
    if (!n->type->rec->complete) {
        error_at(op, "use of incomplete type '%s'", type_name(n->type));
        return bad(op);
    }
    for (m = n->type->rec->members; m; m = m->next)
        if (m->name == name->name)
            return new_member(n, m, name);
    error_at(name, "'%s' has no member '%s'", type_name(n->type),
             name->name->s);
    return bad(name);
}

static Node *indirect(Node *n, Token *t)
{
    n = decay(n);
    if (n->type->kind != T_PTR) {
        error_at(t, "invalid operand of '%s' ('%s')", op_text(t),
                 type_name(n->type));
        return bad(t);
    }
    if (n->kind == N_ADDR && n->type->base == n->a->type
        && (is_lvalue(n->a) || n->type->base->kind == T_FUNC))
        return n->a;
    return new_deref(n, t);
}

static Node *postfix(void)
{
    Node *n, *i;
    Token *t;

    n = primary();
    for (;;) {
        t = tok;
        switch (t->id) {
        case P_LBRACK:
            tok = t->next;
            i = expression();
            expect(P_RBRACK);
            n = decay(n);
            i = decay(i);
            if ((n->type->kind != T_PTR || !is_integer(i->type))
                && (i->type->kind != T_PTR || !is_integer(n->type))) {
                error_at(t, "invalid operands of subscript ('%s' and '%s')",
                         type_name(n->type), type_name(i->type));
                n = bad(t);
                break;
            }
            n = indirect(new_binary(N_ADD, n, i, t), t);
            break;
        case P_LPAREN:
            tok = t->next;
            n = call(n, t);
            break;
        case P_DOT:
        case P_ARROW:
            tok = t->next;
            n = member(n, t);
            break;
        case P_INC:
        case P_DEC:
            tok = t->next;
            n = post_inc(t->id == P_INC ? N_ADD : N_SUB, n, t);
            break;
        default:
            return n;
        }
    }
}

static Node *address_of(Node *n, Token *t)
{
    Node *b;

    if (n->type->kind != T_FUNC) {
        if (!is_lvalue(n)) {
            error_at(t, "operand of '&' is not an lvalue");
            return bad(t);
        }
        if (n->kind == N_MEMBER && n->mem->is_bits) {
            error_at(t, "cannot take the address of a bit-field");
            return bad(t);
        }
        for (b = n; b->kind == N_MEMBER; b = b->a)
            ;
        if (b->kind == N_VAR && b->sym->is_register)
            error_at(t, "address of register variable '%s' requested",
                     b->sym->name ? b->sym->name->s : "?");
    }
    if (n->kind == N_DEREF)
        return n->a->kind == N_NUM ? new_cast(n->a, ptr_to(n->type), t)
            : force_cast(n->a, ptr_to(n->type), t);
    return new_addr(n, ptr_to(n->type), t);
}

static Node *size_of(Token *t)
{
    Node *n;
    Type *ty;

    if (tok->id == P_LPAREN && is_typename(tok->next)) {
        tok = tok->next;
        ty = type_name_decl();
        expect(P_RPAREN);
    } else {
        unevaluated++;
        n = unary();
        unevaluated--;
        ty = n->type;
        if (n->kind == N_MEMBER && n->mem->is_bits)
            error_at(t, "sizeof applied to a bit-field");
    }
    if (ty->kind == T_FUNC || !is_complete(ty)) {
        error_at(t, "sizeof applied to type '%s'", type_name(ty));
        return new_num(1, ty_ulong, t);
    }
    return new_num(type_size(ty), ty_ulong, t);
}

static Node *unary(void)
{
    Token *t;
    Node *n, *r;
    int id;

    t = tok;
    id = t->id;
    switch (id) {
    case P_INC:
    case P_DEC:
        tok = t->next;
        n = unary();
        if (!is_scalar(n->type)) {
            error_at(t, "invalid operand of '%s'", op_text(t));
            return bad(t);
        }
        return op_assign(id == P_INC ? N_ADD : N_SUB, n,
                         new_num(1, ty_int, t), t);
    case P_AND:
        tok = t->next;
        return address_of(cast_expr(), t);
    case P_STAR:
        tok = t->next;
        return indirect(cast_expr(), t);
    case K_SIZEOF:
        tok = t->next;
        return size_of(t);
    case P_PLUS:
    case P_MINUS:
    case P_TILDE:
        tok = t->next;
        n = promote(cast_expr());
        if (id == P_TILDE ? !is_integer(n->type) : !is_arith(n->type)) {
            error_at(t, "invalid operand of unary '%s' ('%s')", op_text(t),
                     type_name(n->type));
            return bad(t);
        }
        if (is_const(n)) {
            if (id == P_PLUS)
                return n;
            if (n->kind == N_FNUM)
                return new_fnum(-n->fnum, n->type, t);
            r = new_num(id == P_TILDE ? ~n->num
                        : (long)-(unsigned long)n->num, n->type, t);
            r->overflow = n->overflow
                || (id == P_MINUS && !is_unsigned(n->type) && n->num < 0
                    && r->num == n->num);
            return r;
        }
        r = new_node(id == P_PLUS ? N_CAST : id == P_MINUS ? N_NEG
                     : N_BITNOT, n->type, t);
        r->a = n;
        return r;
    case P_NOT:
        tok = t->next;
        n = decay(cast_expr());
        if (!is_scalar(n->type)) {
            error_at(t, "invalid operand of '!' ('%s')",
                     type_name(n->type));
            return bad(t);
        }
        if (n->kind == N_NUM)
            return new_num(!n->num, ty_int, t);
        if (n->kind == N_FNUM)
            return new_num(!n->fnum, ty_int, t);
        r = new_node(N_NOT, ty_int, t);
        r->a = n;
        return r;
    }
    return postfix();
}

static Node *cast_expr(void)
{
    Token *t;
    Type *ty;
    Node *n;

    t = tok;
    if (t->id != P_LPAREN || !is_typename(t->next))
        return unary();
    tok = t->next;
    ty = unqual(type_name_decl());
    expect(P_RPAREN);
    if (tok->id == P_LBRACE)
        fatal_at(tok, "compound literals are not C89");
    n = decay(cast_expr());
    if (ty->kind == T_VOID)
        return new_cast(n, ty, t);
    if (!is_scalar(ty) || !is_scalar(n->type)
        || (ty->kind == T_PTR && is_floating(n->type))
        || (n->type->kind == T_PTR && is_floating(ty))) {
        error_at(t, "invalid cast from '%s' to '%s'", type_name(n->type),
                 type_name(ty));
        return bad(t);
    }
    if (is_const(n)) {
        n = new_cast(n, ty, t);
        if (is_const(n))
            return n;
    }
    return force_cast(n, ty, t);
}

/* ---- binary, conditional, assignment ---- */

static int binary_op(int id, int *prec)
{
    static const struct { int id, prec, kind; } ops[] = {
        {P_STAR, 10, N_MUL}, {P_SLASH, 10, N_DIV}, {P_PERCENT, 10, N_MOD},
        {P_PLUS, 9, N_ADD}, {P_MINUS, 9, N_SUB}, {P_SHL, 8, N_SHL},
        {P_SHR, 8, N_SHR}, {P_LT, 7, N_LT}, {P_GT, 7, N_LT},
        {P_LE, 7, N_LE}, {P_GE, 7, N_LE}, {P_EQ, 6, N_EQ}, {P_NE, 6, N_NE},
        {P_AND, 5, N_AND}, {P_XOR, 4, N_XOR}, {P_OR, 3, N_OR},
        {P_ANDAND, 2, N_ANDAND}, {P_OROR, 1, N_OROR}
    };
    size_t i;

    for (i = 0; i < sizeof ops / sizeof ops[0]; i++)
        if (ops[i].id == id) {
            *prec = ops[i].prec;
            return ops[i].kind;
        }
    *prec = 0;
    return 0;
}

static Node *binary(int min)
{
    Node *a, *b;
    Token *t;
    int kind, prec;

    a = cast_expr();
    for (;;) {
        t = tok;
        kind = binary_op(t->id, &prec);
        if (prec == 0 || prec < min)
            return a;
        tok = t->next;
        b = binary(prec + 1);
        if (t->id == P_GT || t->id == P_GE)
            a = new_binary(kind, b, a, t);
        else
            a = new_binary(kind, a, b, t);
    }
}

static Node *conditional(void)
{
    Node *c, *a, *b, *n;
    Token *t;
    Type *ty;

    c = binary(1);
    t = tok;
    if (t->id != P_QUEST)
        return c;
    tok = t->next;
    c = decay(c);
    if (!is_scalar(c->type)) {
        error_at(t, "condition of '?:' has type '%s'", type_name(c->type));
        c = bad(t);
    }
    a = decay(expression());
    expect(P_COLON);
    b = decay(conditional());
    if (is_arith(a->type) && is_arith(b->type)) {
        usual_conv(&a, &b);
        ty = a->type;
    } else if (a->type->kind == T_VOID && b->type->kind == T_VOID) {
        ty = ty_void;
    } else if (is_record(a->type) && compatible(a->type, b->type)) {
        ty = a->type;
    } else {
        ty = common_ptr(a, b, 1);
        if (!ty)
            return bad_operands(a, b, t);
        a = new_cast(a, ty, t);
        b = new_cast(b, ty, t);
    }
    if (is_const(c) && is_scalar(ty)) {
        n = (c->kind == N_NUM ? c->num != 0 : c->fnum != 0) ? a : b;
        return is_const(n) ? n : force_cast(n, ty, t);
    }
    n = new_node(N_COND, ty, t);
    n->a = c;
    n->b = a;
    n->c = b;
    return n;
}

Node *assignment(void)
{
    Node *n, *r;
    Token *t;
    int kind;

    n = conditional();
    t = tok;
    switch (t->id) {
    case P_ASSIGN:
        tok = t->next;
        r = assignment();
        if (!modifiable(n, t))
            return bad(t);
        return new_store(n, assign_conv(r, n->type, t, "assignment"), t);
    case P_MULEQ: kind = N_MUL; break;
    case P_DIVEQ: kind = N_DIV; break;
    case P_MODEQ: kind = N_MOD; break;
    case P_ADDEQ: kind = N_ADD; break;
    case P_SUBEQ: kind = N_SUB; break;
    case P_SHLEQ: kind = N_SHL; break;
    case P_SHREQ: kind = N_SHR; break;
    case P_ANDEQ: kind = N_AND; break;
    case P_XOREQ: kind = N_XOR; break;
    case P_OREQ: kind = N_OR; break;
    default:
        return n;
    }
    tok = t->next;
    return op_assign(kind, n, assignment(), t);
}

Node *expression(void)
{
    Node *n;

    n = assignment();
    while (accept(P_COMMA))
        n = comma(discard(decay(n)), decay(assignment()));
    return n;
}

Node *condition(const char *what)
{
    Node *n;
    Token *t;

    t = expect(P_LPAREN);
    n = decay(expression());
    expect(P_RPAREN);
    if (!is_scalar(n->type)) {
        error_at(t, "%s condition has type '%s'", what, type_name(n->type));
        n = bad(t);
    }
    return n;
}

void check_overflow(Node *n)
{
    if (is_const(n) && n->overflow)
        error_at(n->tok, "overflow in constant expression");
}

long const_int(const char *what)
{
    Node *n;
    Token *t;

    t = tok;
    n = conditional();
    if (n->kind != N_NUM || !is_integer(n->type)) {
        error_at(t, "%s is not an integer constant expression", what);
        return 1;
    }
    check_overflow(n);
    return n->num;
}
