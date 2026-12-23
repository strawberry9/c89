/* x86.c - instruction selection, register allocation and output.
 *
 * select_code() replaces the instructions of each block by ones that x86-64
 * has: operands may be constants or in memory, addresses are folded, and
 * most operations overwrite their first operand ("tied").  Registers that an
 * instruction or the calling convention demands are named directly.
 *
 * Registers are then allocated by graph coloring with iterated coalescing
 * (George and Appel, 1996).  The stack pointer never moves within a
 * function, so slots are addressed from it.
 *
 * Long doubles are not given registers.  Each has a slot; expressions are
 * evaluated on the x87 stack as trees (Ins.xa, Ins.xb). */
#include <stdlib.h>
#include <string.h>
#include "ir.h"

enum { MK_TABLE = 20 };       /* a jump table, label imm */
enum { MAX_USES = 40, FOREVER = 1000000000 };

typedef struct Literal {
    unsigned char bytes[16];
    int size, label;
    struct Literal *next;
} Literal;

static Literal *literals;
static Block *out;            /* the block being filled */
static int *nuse;             /* uses of each value in the IR */
static Ins **made;            /* the machine instruction of a load or a long
                                 double, while it can still be moved */
static char *gone;            /* values folded into their only use */
static int nvalues;           /* size of these arrays */
static int memory_version;
static int *x87_slot;
static int x87_cap;

static int x87_slot_of(int v)
{
    int *p, n;

    if (v >= x87_cap) {
        n = fn->vregs_cap;
        p = ir_alloc((size_t)n * sizeof *p);
        if (x87_cap)
            memcpy(p, x87_slot, (size_t)x87_cap * sizeof *p);
        x87_slot = p;
        x87_cap = n;
    }
    if (!x87_slot[v])
        x87_slot[v] = new_slot(16L, 16);
    return x87_slot[v];
}

/* ---- selection ---- */

static Ins *raw(int op, int ty, int dst, int a, int b)
{
    Ins *i;

    i = ir_alloc(sizeof *i);
    i->op = op;
    i->ty = ty;
    i->dst = dst;
    i->a = a;
    i->b = b;
    return i;
}

static Ins *put(int op, int ty, int dst, int a, int b)
{
    Ins *i;

    i = raw(op, ty, dst, a, b);
    append(out, i);
    return i;
}

static Ins *def_of(int v)
{
    return v < nvalues ? fn->def[v] : NULL;
}

static int is_const(int v, long *c)
{
    Ins *d;

    d = def_of(v);
    if (!d || d->op != O_ICONST)
        return 0;
    *c = d->imm;
    return 1;
}

static int fits32(long v)
{
    return v >= -2147483647L - 1 && v <= 2147483647L;
}

static void take_address(Ins *m, const Ins *d)
{
    m->mk = d->op == O_SLOT ? MK_SLOT : d->op == O_SYM ? MK_SYM
        : d->op == O_ARGA ? MK_ARG : MK_OUT;
    m->slot = d->slot;
    m->sym = d->sym;
    m->disp += d->imm;
}

/* Put a constant into a register. */
static void load_constant(int to, const Ins *d)
{
    Ins *i;

    if (d->op == O_ICONST) {
        put(O_ICONST, d->ty, to, 0, 0)->imm = d->imm;
    } else if (d->op == O_FCONST) {
        put(O_FCONST, d->ty, to, 0, 0)->fnum = d->fnum;
    } else {
        i = put(O_LEA, I64, to, 0, 0);
        take_address(i, d);
    }
}

/* v in a register */
static int in_reg(int v)
{
    Ins *d;
    int t;

    d = def_of(v);
    if (!d || d->block)
        return v;
    t = new_vreg(d->ty);
    load_constant(t, d);
    return t;
}

static int is_gone(int v)
{
    return v < nvalues && gone[v];
}

/* Is the sum d of a symbol's address and something variable better computed
 * once than by each of its users?  There is no addressing mode for it, so each
 * would have to load the symbol's address. */
static int is_shared_sum(const Ins *d)
{
    const Ins *a, *b;

    if (nuse[d->dst] < 2)
        return 0;
    a = def_of(d->a);
    b = def_of(d->b);
    return (a && !a->block && a->op == O_SYM && !(b && !b->block))
        || (b && !b->block && b->op == O_SYM && !(a && !a->block));
}

/* Make m's memory operand address `a` + disp, using what a was computed
 * from as far as the addressing modes go. */
static void set_address(Ins *m, int a, long disp)
{
    Ins *d, *e;
    long c;
    int t, index, scale;

    m->disp = disp;
    index = 0;
    scale = 1;
    for (;;) {
        d = def_of(a);
        if (!d)
            break;
        if (!d->block) {
            if (d->op == O_ICONST)
                break;
            if (d->op == O_SYM && index) {
                t = new_vreg(I64);
                load_constant(t, d);
                a = t;
                break;
            }
            take_address(m, d);
            a = 0;
            break;
        }
        if (d->op != O_ADD || is_gone(d->a) || is_gone(d->b))
            break;
        if (a != m->dst && is_shared_sum(d))
            break;
        if (is_const(d->b, &c)) {
            if (!fits32(m->disp + c))
                break;
            m->disp += c;
            a = d->a;
            continue;
        }
        if (index)
            break;
        /* one operand becomes the index, preferably a scaled one */
        a = d->a;
        index = d->b;
        e = def_of(a);
        if (e && e->op == O_SHL && is_const(e->b, &c) && c >= 1 && c <= 3
            && !is_gone(e->a)) {
            t = a;
            a = index;
            index = t;
        }
        e = def_of(index);
        if (e && !e->block) {         /* only the base can be a constant */
            t = a;
            a = index;
            index = t;
            e = def_of(index);
        }
        if (e && e->op == O_SHL && is_const(e->b, &c) && c >= 1 && c <= 3
            && !is_gone(e->a)) {
            index = e->a;
            scale = 1 << (int)c;
            e = def_of(index);
        }
        if (e && e->op == O_ADD && is_const(e->b, &c) && !is_gone(e->a)
            && fits32(c) && fits32(m->disp + c * scale)) {
            m->disp += c * scale;
            index = e->a;
        }
    }
    if (a) {
        m->mk = MK_REG;
        m->base = in_reg(a);
    }
    if (index) {
        m->index = in_reg(index);
        m->scale = scale;
    }
}

static void copy_address(Ins *to, const Ins *from)
{
    to->mk = from->mk;
    to->base = from->base;
    to->index = from->index;
    to->scale = from->scale;
    to->disp = from->disp;
    to->slot = from->slot;
    to->sym = from->sym;
    to->imm = from->mk == MK_TABLE ? from->imm : to->imm;
    to->fnum = from->fnum;
}

/* Is v just loaded from memory of type mt, and used only here? */
static int can_fold(int v, int mt)
{
    Ins *i;

    if (v >= nvalues || !made[v] || nuse[v] != 1 || gone[v])
        return 0;
    i = made[v];
    return i->op == O_LOAD && i->mt == mt && !i->vol && i->block == out
        && i->ver == memory_version;
}

static void fold_load(Ins *m, int v)
{
    copy_address(m, made[v]);
    remove_ins(made[v]);
    gone[v] = 1;
}

static int natural_mem(int ty)
{
    static const int mt[] = {T_INT, T_LONG, T_FLOAT, T_DOUBLE, T_LDOUBLE};

    return mt[ty];
}

static int foldable(int v)
{
    return v && fn->type[v] != F80 && can_fold(v, natural_mem(fn->type[v]));
}

/* Make v the second operand of m, as a constant or in memory if possible.
 * m must not have a memory operand yet. */
static void set_operand(Ins *m, int v, int imm_ok)
{
    long c;
    Ins *d;

    if (imm_ok && is_const(v, &c) && fits32(c)) {
        m->bimm = 1;
        m->imm = c;
        return;
    }
    d = def_of(v);
    if (d && d->op == O_FCONST && d->ty != F80) {
        m->bmem = 1;
        m->mk = MK_CONST;
        m->fnum = d->fnum;
        m->cc = m->cc ? m->cc : 0;
        return;
    }
    if (foldable(v)) {
        m->bmem = 1;
        fold_load(m, v);
        return;
    }
    m->b = in_reg(v);
}

static void copy_to(int to, int ty, int v)
{
    Ins *d;

    d = def_of(v);
    if (d && !d->block)
        load_constant(to, d);
    else
        put(O_COPY, ty, to, v, 0);
}

/* dst = a op b on a machine that has only a op= b */
static void two_address(int op, int ty, int dst, int a, int b)
{
    Ins *m;
    int t;
    long c;

    if ((op == O_ADD || op == O_MUL || op == O_AND || op == O_OR
         || op == O_XOR || op == O_FADD || op == O_FMUL)
        && !is_const(b, &c)
        && ((foldable(a) && !foldable(b))
            || (b < nvalues && nuse[b] == 1 && a < nvalues && nuse[a] > 1
                && !foldable(b)))) {
        t = a;
        a = b;
        b = t;
    }
    m = raw(op, ty, dst, dst, 0);
    m->tied = 1;
    set_operand(m, b, 1);
    copy_to(dst, ty, a);
    append(out, m);
}

/* A long double operand: a tree to be evaluated on the spot, or NULL with v
 * to be loaded from its slot. */
static Ins *x87_operand(Ins *m, int *v)
{
    Ins *d;

    d = def_of(*v);
    if (d && d->op == O_FCONST) {
        d = raw(O_FCONST, F80, 0, 0, 0);
        d->fnum = fn->def[*v]->fnum;
        d->need = 1;
        *v = 0;
        return d;
    }
    if (*v >= nvalues || nuse[*v] != 1 || !made[*v])
        return NULL;
    d = made[*v];
    if (d->block != out || (d->ver && d->ver != memory_version)
        || d->nregs + m->nregs > 6 || d->need > 5)
        return NULL;
    remove_ins(d);
    gone[*v] = 1;
    d->dst = 0;
    m->nregs += d->nregs;
    if (d->ver)
        m->ver = d->ver;
    *v = 0;
    return d;
}

static void x87_operands(Ins *m, int a, int b)
{
    int na, nb;

    m->a = a;
    m->b = b;
    m->xa = x87_operand(m, &m->a);
    if (b)
        m->xb = x87_operand(m, &m->b);
    na = m->xa ? m->xa->need : 1;
    nb = b ? 1 + (m->xb ? m->xb->need : 1) : 0;
    m->need = na > nb ? na : nb;
}

/* A new long double value that may move into its use. */
static void x87_value(Ins *m, int v)
{
    m->dst = v;
    if (m->base)
        m->nregs++;
    if (m->index)
        m->nregs++;
    if (m->b && !m->xa && fn->type[m->b] != F80)
        m->nregs++;
    if (!m->need)
        m->need = 1;
    append(out, m);
    if (v < nvalues && !m->vol)
        made[v] = m;
}

static void compare_operands(Ins *m, const Ins *i)
{
    Ins *d;
    int a, b, t;
    long c;

    a = i->a;
    b = i->b;
    m->cc = i->cc;
    if (i->ty == F80) {
        x87_operands(m, a, b);
        return;
    }
    if (i->ty >= F32) {               /* see print_compare */
        m->a = in_reg(b);
        set_operand(m, a, 0);
        return;
    }
    d = def_of(a);
    if (is_const(b, &c) && c == 0 && (i->cc == CC_EQ || i->cc == CC_NE)
        && d && d->op == O_AND && nuse[a] == 1 && !is_gone(d->a)
        && !is_gone(d->b)) {
        m->mark = 1;                  /* test instead of cmp */
        a = d->a;
        b = d->b;
    }
    if (foldable(a) && !foldable(b)) {
        m->bmem = 2;
        fold_load(m, a);
        if (is_const(b, &c) && fits32(c)) {
            m->bimm = 1;
            m->imm = c;
        } else {
            t = in_reg(b);
            m->b = t;
        }
        return;
    }
    set_operand(m, b, 1);
    m->a = in_reg(a);
}

static void select_binary(Ins *i)
{
    Ins *m, *d;
    long c;
    int k;

    switch (i->op) {
    case O_ADD:
        /* does it take more than one addition? */
        m = raw(O_LEA, i->ty, i->dst, 0, 0);
        d = def_of(i->a);
        k = d && d->block && !is_gone(i->a) && !is_gone(i->b)
            && (d->op == O_SHL || d->op == O_ADD);
        d = def_of(i->b);
        k |= d && d->block && !is_gone(i->a) && !is_gone(i->b)
            && (d->op == O_SHL || d->op == O_ADD);
        d = def_of(i->a);
        if (d && !d->block)
            k = 1;                    /* a slot or symbol */
        if (k) {
            set_address(m, i->dst, 0L);
            if ((m->index && (m->scale > 1 || m->disp)) || !m->base) {
                append(out, m);
                return;
            }
        }
        break;
    case O_MUL:
        if (!is_const(i->b, &c))
            break;
        if (c == 3 || c == 5 || c == 9) {
            m = raw(O_LEA, i->ty, i->dst, 0, 0);
            m->mk = MK_REG;
            m->base = m->index = in_reg(i->a);
            m->scale = (int)c - 1;
            append(out, m);
            return;
        }
        if (fits32(c)) {
            m = raw(O_MULI, i->ty, i->dst, 0, 0);
            set_operand(m, i->a, 0);
            m->imm = c;
            append(out, m);
            return;
        }
        break;
    case O_SHL:
    case O_SHR:
    case O_SAR:
        if (is_const(i->b, &c)) {
            copy_to(i->dst, i->ty, i->a);
            m = put(i->op, i->ty, i->dst, i->dst, 0);
            m->bimm = 1;
            m->imm = c & (i->ty == I32 ? 31 : 63);
        } else {
            copy_to(i->dst, i->ty, i->a);
            copy_to(RCX, I32, i->b);
            m = put(i->op, i->ty, i->dst, i->dst, RCX);
        }
        m->tied = 1;
        return;
    case O_DIV:
    case O_MOD:
    case O_UDIV:
    case O_UMOD:
    case O_MULHS:
    case O_MULHU:
        k = i->op;
        m = raw(k == O_DIV || k == O_MOD ? O_DIVX : k == O_MULHS ? O_MULHSX
                : k == O_MULHU ? O_MULHUX : O_UDIVX, i->ty, 0, 0, 0);
        set_operand(m, i->b, 0);
        copy_to(RAX, i->ty, i->a);
        append(out, m);
        put(O_COPY, i->ty, i->dst, k == O_DIV || k == O_UDIV ? RAX : RDX,
            0);
        return;
    }
    two_address(i->op, i->ty, i->dst, i->a, i->b);
}

/* Copy up to 128 bytes in pieces, more with rep movs. */
static void select_memcpy(Ins *i)
{
    static const int sizes[] = {16, 8, 4, 2, 1};
    static const int types[] = {M_16, T_LONG, T_INT, T_USHORT, T_UCHAR};
    Ins *m;
    long off;
    int k, t;

    memory_version++;
    if (i->imm > 128) {
        m = raw(O_REPMOVS, 0, 0, 0, 0);
        m->imm = i->imm;
        copy_to(RDI, I64, i->a);
        copy_to(RSI, I64, i->b);
        append(out, m);
        return;
    }
    k = 0;
    for (off = 0; off < i->imm; off += sizes[k]) {
        while (off + sizes[k] > i->imm)
            k++;
        t = new_vreg(k == 0 ? F64 : k == 1 ? I64 : I32);
        fn->var[t] = 1;               /* not to be spilled */
        m = raw(O_LOAD, fn->type[t], t, 0, 0);
        m->mt = types[k];
        set_address(m, i->b, off);
        append(out, m);
        m = raw(O_STORE, fn->type[t], 0, 0, t);
        m->mt = types[k];
        set_address(m, i->a, off);
        append(out, m);
    }
}

static void select_store(Ins *i)
{
    Ins *m, *d;
    int v, size;
    long c;
    float f;
    int bits;

    m = raw(O_STORE, i->ty, 0, 0, 0);
    m->mt = i->mt;
    m->vol = i->vol;
    v = i->b;
    if (i->ty == F80) {
        x87_operands(m, v, 0);
        set_address(m, i->a, i->disp);
        append(out, m);
        memory_version++;
        return;
    }
    /* a narrow store has no use for an extension */
    size = mem_size(i->mt);
    while (size < 4 && (d = def_of(v)) != NULL && d->block
           && ((d->op >= O_SEXT8 && d->op <= O_ZEXT16
                && (size == 1 || d->op >= O_SEXT16)) || d->op == O_TRUNC)
           && !is_gone(d->a))
        v = d->a;
    d = def_of(v);
    if (is_const(v, &c) && fits32(c)) {
        m->bimm = 1;
        m->imm = c;
    } else if (d && d->op == O_FCONST && i->ty == F32) {
        f = (float)d->fnum;
        memcpy(&bits, &f, 4);
        m->bimm = 1;
        m->imm = bits;
        m->mt = T_INT;
    } else {
        m->b = in_reg(v);
    }
    set_address(m, i->a, i->disp);
    append(out, m);
    memory_version++;
}

static void select_call(Ins *i)
{
    Ins *m;
    Call *c;
    int k;

    c = i->call;
    m = raw(O_CALL, 0, 0, i->a ? in_reg(i->a) : 0, 0);
    m->call = c;
    for (k = 0; k < c->nargs; k++)
        copy_to(c->hard[k], fn->type[c->arg[k]], c->arg[k]);
    if (c->nfp >= 0)
        put(O_ICONST, I32, RAX, 0, 0)->imm = c->nfp;
    append(out, m);
    memory_version++;
    if (c->f80)
        m->dst = i->dst;
    for (k = 0; k < c->nres; k++)
        put(O_COPY, fn->type[c->res[k]], c->res[k], c->reshard[k], 0);
}

static void select_convert(Ins *i)
{
    Ins *m;
    int from;

    from = fn->type[i->a];
    m = raw(i->op, i->ty, i->dst, 0, 0);
    m->cc = from;
    if (from == F80)
        x87_operands(m, i->a, 0);
    else
        set_operand(m, i->a, 0);
    if (i->ty == F80) {
        m->ver = m->bmem && m->mk != MK_CONST ? memory_version : 0;
        x87_value(m, i->dst);
    } else {
        append(out, m);
    }
}

static void select_ins(Ins *i, const int *phi_var)
{
    Ins *m;
    int t, k;

    switch (i->op) {
    case O_PHI:
        put(O_COPY, i->ty, i->dst, phi_var[i->dst], 0);
        return;
    case O_PARAM:
        put(O_COPY, i->ty, i->dst, (int)i->imm, 0);
        return;
    case O_LOAD:
        m = raw(O_LOAD, i->ty, i->dst, 0, 0);
        m->mt = i->mt;
        m->vol = i->vol;
        m->ver = memory_version;
        set_address(m, i->a, i->disp);
        if (i->ty == F80) {
            x87_value(m, i->dst);
            return;
        }
        append(out, m);
        made[i->dst] = m;
        return;
    case O_NEG:
    case O_NOT:
        copy_to(i->dst, i->ty, i->a);
        put(i->op, i->ty, i->dst, i->dst, 0)->tied = 1;
        return;
    case O_SEXT32:
    case O_ZEXT32:
        if (can_fold(i->a, T_INT)) {
            m = raw(O_LOAD, I64, i->dst, 0, 0);
            m->mt = i->op == O_SEXT32 ? T_INT : T_UINT;
            fold_load(m, i->a);
            append(out, m);
            return;
        }
        /* fall through */
    case O_SEXT8:
    case O_ZEXT8:
    case O_SEXT16:
    case O_ZEXT16:
        put(i->op, i->ty, i->dst, in_reg(i->a), 0);
        return;
    case O_TRUNC:
        copy_to(i->dst, I32, i->a);
        return;
    case O_FADD:
    case O_FSUB:
    case O_FMUL:
    case O_FDIV:
        if (i->ty != F80) {
            two_address(i->op, i->ty, i->dst, i->a, i->b);
            return;
        }
        /* fall through */
    case O_FNEG:
        if (i->ty != F80) {
            copy_to(i->dst, i->ty, i->a);
            put(O_FNEG, i->ty, i->dst, i->dst, 0)->tied = 1;
            return;
        }
        m = raw(i->op, F80, 0, 0, 0);
        x87_operands(m, i->a, i->b);
        x87_value(m, i->dst);
        return;
    case O_I2F:
    case O_F2I:
    case O_F2F:
        select_convert(i);
        return;
    case O_BITS:
        if (can_fold(i->a, i->ty == I64 ? T_DOUBLE : T_LONG)) {
            m = raw(O_LOAD, i->ty, i->dst, 0, 0);
            m->mt = i->ty == I64 ? T_LONG : T_DOUBLE;
            fold_load(m, i->a);
            append(out, m);
            return;
        }
        put(O_BITS, i->ty, i->dst, in_reg(i->a), 0);
        return;
    case O_SQRT:
        put(O_SQRT, F64, i->dst, in_reg(i->a), 0);
        return;
    case O_SET:
        if ((i->ty == F32 || i->ty == F64)
            && (i->cc == CC_EQ || i->cc == CC_NE)) {
            t = new_vreg(i->ty);
            m = raw(O_FCMP, i->ty, t, t, 0);
            m->tied = 1;
            m->cc = i->cc;
            set_operand(m, i->b, 0);
            copy_to(t, i->ty, i->a);
            append(out, m);
            put(O_MOVMASK, i->ty, i->dst, t, 0);
            m = put(O_AND, I32, i->dst, i->dst, 0);
            m->tied = 1;
            m->bimm = 1;
            m->imm = 1;
            return;
        }
        m = raw(O_SET, i->ty, i->dst, 0, 0);
        compare_operands(m, i);
        append(out, m);
        return;
    case O_STORE:
        select_store(i);
        return;
    case O_MEMCPY:
        select_memcpy(i);
        return;
    case O_CALL:
        select_call(i);
        return;
    case O_VASAVE:
        m = raw(O_VASAVE, 0, 0, 0, 0);
        set_address(m, i->a, 0L);
        append(out, m);
        return;
    case O_JMP:
        put(O_JMP, 0, 0, 0, 0)->t = i->t;
        return;
    case O_CBR:
        m = raw(O_CBR, i->ty, 0, 0, 0);
        m->t = i->t;
        m->f = i->f;
        compare_operands(m, i);
        append(out, m);
        return;
    case O_JTAB:
        t = new_vreg(I64);
        k = in_reg(i->a);
        m = put(O_LEA, I64, t, 0, 0);
        m->mk = MK_TABLE;
        m->imm = new_label();
        i->imm = m->imm;
        m = put(O_JTAB, I64, 0, k, t);
        m->imm = i->imm;
        m->targets = i->targets;
        m->ntargets = i->ntargets;
        return;
    case O_RET:
        m = raw(O_RET, i->ty, 0, 0, 0);
        m->call = i->call;
        if (i->ty == F80 && i->a)
            x87_operands(m, i->a, 0);
        for (k = 0; k < i->call->nargs; k++)
            copy_to(i->call->hard[k], fn->type[i->call->arg[k]],
                    i->call->arg[k]);
        append(out, m);
        return;
    }
    select_binary(i);
}

static Block *successor(const Ins *i, int k)
{
    if (i->op == O_JTAB)
        return k < i->ntargets ? i->targets[k] : NULL;
    return k == 0 ? i->t : k == 1 ? i->f : NULL;
}

/* Hand the PHIs of the next blocks their values.  Each PHI gets a variable
 * of its own, written here and read at the start of its block, so the copies
 * cannot disturb each other; coalescing removes most of them. */
static void leave_block(const Ins *last, const Block *from, int *phi_var)
{
    Block *s;
    Ins *i;
    int k, j, v;

    for (k = 0; (s = successor(last, k)) != NULL; k++) {
        for (j = 0; j < k; j++)
            if (successor(last, j) == s)
                break;
        if (j < k)
            continue;
        for (i = s->first; i && i->op == O_PHI; i = i->next)
            for (j = 0; j < i->nargs; j++) {
                if (i->from[j] != from)
                    continue;
                v = i->args[j];
                if (i->ty == F80) {
                    Ins *m;

                    m = raw(O_COPY, F80, phi_var[i->dst], 0, 0);
                    x87_operands(m, v, 0);
                    append(out, m);
                } else {
                    copy_to(phi_var[i->dst], i->ty, v);
                }
            }
    }
}

static void select_code(void)
{
    Ins *i, *next, **first;
    int k, j, *u, *phi_var;

    nvalues = fn->nvregs;
    nuse = ir_alloc((size_t)nvalues * sizeof *nuse);
    made = ir_alloc((size_t)nvalues * sizeof *made);
    gone = ir_alloc((size_t)nvalues);
    phi_var = ir_alloc((size_t)nvalues * sizeof *phi_var);
    first = ir_alloc((size_t)(fn->nblocks + 1) * sizeof *first);
    x87_slot = NULL;
    x87_cap = 0;
    for (k = 0; k < fn->nblocks; k++) {
        first[k] = fn->block[k]->first;
        for (i = first[k]; i; i = i->next) {
            for (j = 0; (u = use_of(i, j)) != NULL; j++)
                if (*u >= NHARD)
                    nuse[*u]++;
            if (i->op == O_PHI)
                phi_var[i->dst] = new_vreg(i->ty);
        }
    }
    /* the old lists must survive while PHIs are looked up */
    for (k = 0; k < fn->nblocks; k++) {
        Block *b;

        b = ir_alloc(sizeof *b);
        b->first = b->last = NULL;
        out = b;
        memory_version = 1;
        for (i = first[k]; i; i = next) {
            next = i->next;
            if (!next)
                leave_block(i, fn->block[k], phi_var);
            select_ins(i, phi_var);
        }
        fn->block[k]->front = &fn->block[k]->idom;    /* room for one */
        fn->block[k]->idom = b;
    }
    for (k = 0; k < fn->nblocks; k++) {
        fn->block[k]->first = fn->block[k]->idom->first;
        fn->block[k]->last = fn->block[k]->idom->last;
        for (i = fn->block[k]->first; i; i = i->next)
            i->block = fn->block[k];
    }
}

/* ---- what instructions read and write ---- */

static int add_uses(Ins *i, int **u, int n)
{
    if (i->a)
        u[n++] = &i->a;
    if (i->b)
        u[n++] = &i->b;
    if (i->base)
        u[n++] = &i->base;
    if (i->index)
        u[n++] = &i->index;
    if (i->xa)
        n = add_uses(i->xa, u, n);
    if (i->xb)
        n = add_uses(i->xb, u, n);
    return n;
}

static int hard_uses(const Ins *i, int *r)
{
    int n, k;

    n = 0;
    switch (i->op) {
    case O_CALL:
        if (i->call->nfp >= 0)
            r[n++] = RAX;
        /* fall through */
    case O_RET:
        for (k = 0; k < i->call->nargs; k++)
            r[n++] = i->call->hard[k];
        break;
    case O_DIVX: case O_UDIVX: case O_MULHSX: case O_MULHUX:
        r[n++] = RAX;
        break;
    case O_REPMOVS:
        r[n++] = RDI;
        r[n++] = RSI;
        break;
    case O_VASAVE:
        r[n++] = RAX;
        r[n++] = RDI;
        r[n++] = RSI;
        r[n++] = RDX;
        r[n++] = RCX;
        r[n++] = R8;
        r[n++] = R9;
        for (k = 0; k < 8; k++)
            r[n++] = XMM0 + k;
        break;
    }
    return n;
}

static int hard_defs(const Ins *i, int *r)
{
    static const int volatile_gp[] = {
        RAX, RCX, RDX, RSI, RDI, R8, R9, R10, R11
    };
    int n, k;

    n = 0;
    switch (i->op) {
    case O_CALL:
        for (k = 0; k < 9; k++)
            r[n++] = volatile_gp[k];
        for (k = 0; k < 16; k++)
            r[n++] = XMM0 + k;
        break;
    case O_DIVX: case O_UDIVX: case O_MULHSX: case O_MULHUX:
        r[n++] = RAX;
        r[n++] = RDX;
        break;
    case O_REPMOVS:
        r[n++] = RDI;
        r[n++] = RSI;
        r[n++] = RCX;
        break;
    }
    return n;
}

static int has_effect(const Ins *i)
{
    switch (i->op) {
    case O_STORE: case O_CALL: case O_VASAVE: case O_JMP: case O_CBR:
    case O_JTAB: case O_RET: case O_REPMOVS: case O_DIVX: case O_UDIVX:
    case O_MULHSX: case O_MULHUX:
        return 1;
    }
    return i->vol || i->dst < NHARD || i->bmem == 2;
}

static void remove_unused(void)
{
    int *count, k, j, n, again, *u[MAX_USES];
    Ins *i, *prev;

    count = ir_alloc((size_t)fn->nvregs * sizeof *count);
    for (k = 0; k < fn->nblocks; k++)
        for (i = fn->block[k]->first; i; i = i->next) {
            n = add_uses(i, u, 0);
            for (j = 0; j < n; j++)
                count[*u[j]] += !(i->tied && u[j] == &i->a);
        }
    do {
        again = 0;
        for (k = fn->nblocks - 1; k >= 0; k--)
            for (i = fn->block[k]->last; i; i = prev) {
                prev = i->prev;
                if (has_effect(i) || count[i->dst])
                    continue;
                n = add_uses(i, u, 0);
                for (j = 0; j < n; j++)
                    count[*u[j]] -= !(i->tied && u[j] == &i->a);
                remove_ins(i);
                again = 1;
            }
    } while (again);
}

/* ---- register allocation ---- */

enum {
    AT_START, AT_SIMPLIFY, AT_FREEZE, AT_SPILL, AT_STACK, AT_COALESCED,
    AT_COLORED, AT_SPILLED
};
enum { M_WORK, M_ACTIVE, M_DONE };

typedef struct Link {
    int to, next;
} Link;

typedef struct Move {
    int dst, src, state;
} Move;

/* A function whose graph would have more edges than this is left to the simple
 * code generator, as thousands of variables in use at once would take
 * gigabytes. */
#ifndef MAX_EDGES
#define MAX_EDGES 8000000
#endif

static int nregs_;            /* number of nodes */
static int *degree, *alias, *color, *where;
static int *adj;              /* first link of each node */
static int *moves;
static double *cost;
static Link *links;
static int nlinks, links_cap;
static Move *move;
static int nmoves, moves_cap;
static unsigned long *pairs;  /* a hash set of edges */
static unsigned long npairs, pairs_cap;
static int *stack, nstack;
static int *todo, ntodo, todo_cap;    /* to simplify */
static int *freeze, nfreeze, freeze_cap;
static int *work_move, nwork_move, work_move_cap;
static int *stamp, stamp_now;

static void *more(void *p, int n, int *cap, size_t size)
{
    if (n < *cap)
        return p;
    *cap = *cap ? *cap * 2 : 1024;
    p = realloc(p, (size_t)*cap * size);
    if (!p)
        die("out of memory");
    return p;
}

static int is_sse(int v)
{
    return v < NHARD ? v >= XMM0 : fn->type[v] >= F32;
}

static int colors(int v)
{
    return is_sse(v) ? 16 : 15;       /* all but %rsp */
}

static unsigned long *pair_place(unsigned long key)
{
    unsigned long h;

    h = key * 0x9e3779b97f4a7c15UL >> 20;
    for (h &= pairs_cap - 1; pairs[h] && pairs[h] != key;
         h = (h + 1) & (pairs_cap - 1))
        ;
    return &pairs[h];
}

static unsigned long pair_key(int a, int b)
{
    return a < b ? (unsigned long)a << 32 | (unsigned long)b
        : (unsigned long)b << 32 | (unsigned long)a;
}

static int interfere(int a, int b)
{
    return *pair_place(pair_key(a, b)) != 0;
}

static void add_link(int *head, int to)
{
    links = more(links, nlinks + 1, &links_cap, sizeof *links);
    nlinks++;
    links[nlinks].to = to;
    links[nlinks].next = *head;
    *head = nlinks;
}

static void add_edge(int a, int b)
{
    unsigned long *p, *old, k, n;

    if (a == b || is_sse(a) != is_sse(b) || npairs >= MAX_EDGES)
        return;
    p = pair_place(pair_key(a, b));
    if (*p)
        return;
    *p = pair_key(a, b);
    if (++npairs * 2 > pairs_cap) {
        old = pairs;
        n = pairs_cap;
        pairs_cap *= 2;
        pairs = calloc(pairs_cap, sizeof *pairs);
        if (!pairs)
            die("out of memory");
        for (k = 0; k < n; k++)
            if (old[k])
                *pair_place(old[k]) = old[k];
        free(old);
    }
    if (a >= NHARD) {
        add_link(&adj[a], b);
        degree[a]++;
    }
    if (b >= NHARD) {
        add_link(&adj[b], a);
        degree[b]++;
    }
}

static int in_graph(int v)
{
    return v && (v < NHARD || fn->type[v] != F80);
}

static void find_liveness(unsigned long *sets, size_t words)
{
    Block *b, *s;
    Ins *i;
    int k, j, n, *u[MAX_USES], again;
    size_t w;
    unsigned long x;

    for (k = 0; k < fn->nblocks; k++) {
        b = fn->block[k];
        b->in = sets + 4 * words * (size_t)k;
        b->out = b->in + words;
        b->use = b->out + words;
        b->def = b->use + words;
        for (i = b->first; i; i = i->next) {
            n = add_uses(i, u, 0);
            for (j = 0; j < n; j++)
                if (*u[j] >= NHARD && !(b->def[*u[j] / 64] >> *u[j] % 64 & 1))
                    b->use[*u[j] / 64] |= 1UL << *u[j] % 64;
            if (i->dst >= NHARD)
                b->def[i->dst / 64] |= 1UL << i->dst % 64;
        }
    }
    do {
        again = 0;
        for (k = fn->nblocks - 1; k >= 0; k--) {
            b = fn->block[k];
            for (j = 0; (s = successor(b->last, j)) != NULL; j++)
                for (w = 0; w < words; w++)
                    b->out[w] |= s->in[w];
            for (w = 0; w < words; w++) {
                x = b->use[w] | (b->out[w] & ~b->def[w]);
                if (x != b->in[w]) {
                    b->in[w] = x;
                    again = 1;
                }
            }
        }
    } while (again);
}

/* the set of live registers while walking through a block */
static int *live, *live_at, nlive;

static void live_add(int v)
{
    if (!live_at[v]) {
        live[nlive++] = v;
        live_at[v] = nlive;
    }
}

static void live_remove(int v)
{
    int last;

    if (live_at[v]) {
        last = live[--nlive];
        live[live_at[v] - 1] = last;
        live_at[last] = live_at[v];
        live_at[v] = 0;
    }
}

static void build_graph(void)
{
    unsigned long *sets, x;
    size_t words, w;
    Block *b;
    Ins *i;
    int k, j, n, nd, d[40], r[40], nr, *u[MAX_USES], v;
    double weight;

    words = (size_t)nregs_ / 64 + 1;
    sets = calloc((size_t)fn->nblocks * 4 * words, sizeof *sets);
    live = calloc((size_t)nregs_ + 1, sizeof *live);
    live_at = calloc((size_t)nregs_ + 1, sizeof *live_at);
    if (!sets || !live || !live_at)
        die("out of memory");
    find_liveness(sets, words);
    for (k = 0; k < fn->nblocks; k++) {
        b = fn->block[k];
        weight = 1.0;
        for (j = 0; j < b->depth && j < 6; j++)
            weight *= 8.0;
        for (w = 0; w < words; w++)
            for (x = b->out[w], v = (int)w * 64; x; x >>= 1, v++)
                if (x & 1 && in_graph(v))
                    live_add(v);
        for (i = b->last; i; i = i->prev) {
            n = add_uses(i, u, 0);
            if (i->op == O_COPY && in_graph(i->dst) && in_graph(i->a)
                && is_sse(i->dst) == is_sse(i->a)) {
                live_remove(i->a);
                move = more(move, nmoves, &moves_cap, sizeof *move);
                move[nmoves].dst = i->dst;
                move[nmoves].src = i->a;
                move[nmoves].state = M_WORK;
                add_link(&moves[i->dst], nmoves);
                add_link(&moves[i->a], nmoves);
                work_move = more(work_move, nwork_move, &work_move_cap,
                                 sizeof *work_move);
                work_move[nwork_move++] = nmoves++;
            }
            nd = hard_defs(i, d);
            if (in_graph(i->dst))
                d[nd++] = i->dst;
            for (j = 0; j < nd; j++)
                live_add(d[j]);
            for (j = 0; j < nd; j++) {
                for (v = 0; v < nlive; v++)
                    add_edge(live[v], d[j]);
                if (d[j] >= NHARD)
                    cost[d[j]] += weight;
            }
            for (j = 0; j < nd; j++)
                live_remove(d[j]);
            nr = hard_uses(i, r);
            for (j = 0; j < nr; j++)
                live_add(r[j]);
            for (j = 0; j < n; j++) {
                if (!in_graph(*u[j]))
                    continue;
                live_add(*u[j]);
                if (*u[j] >= NHARD)
                    cost[*u[j]] += weight;
                /* these write %rdx before they read the divisor */
                if (i->op == O_DIVX || i->op == O_UDIVX) {
                    add_edge(*u[j], RAX);
                    add_edge(*u[j], RDX);
                }
            }
        }
        while (nlive > 0)
            live_remove(live[nlive - 1]);
    }
    free(sets);
    free(live);
    free(live_at);
}

static int has_moves(int v)
{
    int l;

    for (l = moves[v]; l; l = links[l].next)
        if (move[links[l].to].state != M_DONE)
            return 1;
    return 0;
}

static void enable_moves(int v)
{
    int l, m;

    for (l = moves[v]; l; l = links[l].next) {
        m = links[l].to;
        if (move[m].state == M_ACTIVE) {
            move[m].state = M_WORK;
            work_move = more(work_move, nwork_move, &work_move_cap,
                             sizeof *work_move);
            work_move[nwork_move++] = m;
        }
    }
}

static void set_todo(int v)
{
    where[v] = AT_SIMPLIFY;
    todo = more(todo, ntodo, &todo_cap, sizeof *todo);
    todo[ntodo++] = v;
}

static void set_freeze(int v)
{
    where[v] = AT_FREEZE;
    freeze = more(freeze, nfreeze, &freeze_cap, sizeof *freeze);
    freeze[nfreeze++] = v;
}

static int is_removed(int v)
{
    return where[v] == AT_STACK || where[v] == AT_COALESCED;
}

static void lower_degree(int v)
{
    int l;

    if (v < NHARD)
        return;
    if (degree[v]-- != colors(v))
        return;
    enable_moves(v);
    for (l = adj[v]; l; l = links[l].next)
        if (!is_removed(links[l].to) && links[l].to >= NHARD)
            enable_moves(links[l].to);
    if (where[v] == AT_SPILL) {
        if (has_moves(v))
            set_freeze(v);
        else
            set_todo(v);
    }
}

static int representative(int v)
{
    while (where[v] == AT_COALESCED)
        v = alias[v];
    return v;
}

static void maybe_todo(int v)
{
    if (v >= NHARD && !has_moves(v) && degree[v] < colors(v)
        && where[v] == AT_FREEZE)
        set_todo(v);
}

static int can_coalesce(int u, int v)
{
    int l, t, n, k;

    if (u < NHARD) {                  /* George's test */
        for (l = adj[v]; l; l = links[l].next) {
            t = links[l].to;
            if (!is_removed(t) && t >= NHARD && degree[t] >= colors(t)
                && !interfere(t, u))
                return 0;
            if (t < NHARD && t == u)
                return 0;
        }
        return 1;
    }
    /* Briggs's: the result has few neighbors that matter */
    stamp_now++;
    n = 0;
    for (k = 0; k < 2; k++)
        for (l = adj[k ? v : u]; l; l = links[l].next) {
            t = links[l].to;
            if (is_removed(t) || stamp[t] == stamp_now)
                continue;
            stamp[t] = stamp_now;
            if (t < NHARD || degree[t] >= colors(t))
                n++;
        }
    return n < colors(u);
}

static void coalesce(int m)
{
    int u, v, t, l, last;

    u = representative(move[m].dst);
    v = representative(move[m].src);
    if (v < NHARD) {
        t = u;
        u = v;
        v = t;
    }
    if (u == v) {
        move[m].state = M_DONE;
        maybe_todo(u);
        return;
    }
    if (v < NHARD || interfere(u, v)) {
        move[m].state = M_DONE;
        maybe_todo(u);
        maybe_todo(v);
        return;
    }
    if (!can_coalesce(u, v)) {
        move[m].state = M_ACTIVE;
        return;
    }
    move[m].state = M_DONE;
    where[v] = AT_COALESCED;
    alias[v] = u;
    cost[u] += cost[v];
    if (fn->var[v] && u >= NHARD)
        fn->var[u] = 1;
    /* join the lists of moves */
    last = 0;
    for (l = moves[v]; l; l = links[l].next)
        last = l;
    if (last) {
        links[last].next = moves[u];
        moves[u] = moves[v];
    }
    enable_moves(v);
    for (l = adj[v]; l; l = links[l].next) {
        t = links[l].to;
        if (is_removed(t))
            continue;
        add_edge(t, u);
        lower_degree(t);
    }
    if (u >= NHARD && degree[u] >= colors(u) && where[u] == AT_FREEZE)
        where[u] = AT_SPILL;
    maybe_todo(u);
}

static void freeze_moves(int v)
{
    int l, m, other;

    for (l = moves[v]; l; l = links[l].next) {
        m = links[l].to;
        if (move[m].state == M_DONE)
            continue;
        move[m].state = M_DONE;
        other = representative(move[m].dst);
        if (other == representative(v))
            other = representative(move[m].src);
        maybe_todo(other);
    }
}

static int choose_spill(void)
{
    int v, best;
    double c, least;

    best = 0;
    least = 0.0;
    for (v = NHARD; v < nregs_; v++) {
        if (where[v] != AT_SPILL)
            continue;
        c = fn->var[v] ? 1e30 : cost[v] / degree[v];
        if (!best || c < least) {
            best = v;
            least = c;
        }
    }
    return best;
}

static void simplify_graph(void)
{
    int v, l;

    for (v = NHARD; v < nregs_; v++) {
        if (!in_graph(v) || (!adj[v] && !moves[v] && cost[v] == 0.0))
            continue;
        if (degree[v] >= colors(v))
            where[v] = AT_SPILL;
        else if (has_moves(v))
            set_freeze(v);
        else
            set_todo(v);
    }
    for (;;) {
        if (ntodo > 0) {
            v = todo[--ntodo];
            if (where[v] != AT_SIMPLIFY)
                continue;
            where[v] = AT_STACK;
            stack[nstack++] = v;
            for (l = adj[v]; l; l = links[l].next)
                if (!is_removed(links[l].to))
                    lower_degree(links[l].to);
        } else if (nwork_move > 0) {
            l = work_move[--nwork_move];
            if (move[l].state == M_WORK)
                coalesce(l);
        } else if (nfreeze > 0) {
            v = freeze[--nfreeze];
            if (where[v] != AT_FREEZE)
                continue;
            set_todo(v);
            freeze_moves(v);
        } else {
            v = choose_spill();
            if (!v)
                break;
            set_todo(v);
            freeze_moves(v);
        }
    }
}

/* Returns the number of registers that must be spilled. */
static int assign_colors(void)
{
    static const int order[] = {
        RAX, RCX, RDX, RSI, RDI, R8, R9, R10, R11, RBX, RBP, R12, R13, R14,
        R15
    };
    char used[NHARD], taken[NHARD];
    int v, l, k, c, t, spilled;

    memset(used, 0, sizeof used);
    for (v = 1; v < NHARD; v++) {
        color[v] = v;
        where[v] = AT_COLORED;
    }
    spilled = 0;
    while (nstack > 0) {
        v = stack[--nstack];
        memset(taken, 0, sizeof taken);
        for (l = adj[v]; l; l = links[l].next) {
            t = representative(links[l].to);
            if (where[t] == AT_COLORED)
                taken[color[t]] = 1;
        }
        c = 0;
        /* a register that saves a move */
        for (l = moves[v]; l && !c; l = links[l].next) {
            t = representative(move[links[l].to].dst);
            if (t == v)
                t = representative(move[links[l].to].src);
            if (t != v && where[t] == AT_COLORED && color[t] != RSP
                && !taken[color[t]])
                c = color[t];
        }
        if (!c && is_sse(v)) {
            for (k = 0; k < 16 && !c; k++)
                if (!taken[XMM0 + k])
                    c = XMM0 + k;
        } else if (!c) {
            for (k = 0; k < 15 && !c; k++)
                if (!taken[order[k]] && (k < 9 || used[order[k]]))
                    c = order[k];
            for (k = 9; k < 15 && !c; k++)
                if (!taken[order[k]])
                    c = order[k];
        }
        if (!c) {
            where[v] = AT_SPILLED;
            spilled++;
            continue;
        }
        used[c] = 1;
        where[v] = AT_COLORED;
        color[v] = c;
    }
    return spilled;
}

/* ---- spilling ---- */

static int *spill_slot;       /* by representative */

static int slot_if_spilled(int v)
{
    int r;

    if (v < NHARD || v >= nregs_ || fn->type[v] == F80)
        return 0;
    r = representative(v);
    if (where[r] != AT_SPILLED)
        return 0;
    if (!spill_slot[r])
        spill_slot[r] = new_slot(8L, 8);
    return spill_slot[r];
}

static int spill_temp(int ty)
{
    int t;

    t = new_vreg(ty);
    fn->var[t] = 1;
    return t;
}

static Ins *slot_access(int op, int ty, int v, int slot)
{
    Ins *m;

    m = raw(op, ty, op == O_LOAD ? v : 0, 0, op == O_STORE ? v : 0);
    m->mt = natural_mem(ty);
    m->mk = MK_SLOT;
    m->slot = slot;
    return m;
}

static void insert_after(Ins *at, Ins *i)
{
    if (at->next)
        insert_before(at->next, i);
    else
        append(at->block, i);
}

static int takes_memory(const Ins *i)
{
    if (i->bimm || i->bmem || i->xa)
        return 0;
    switch (i->op) {
    case O_ADD: case O_SUB: case O_AND: case O_OR: case O_XOR: case O_MUL:
    case O_FADD: case O_FSUB: case O_FMUL: case O_FDIV: case O_FCMP:
    case O_SET: case O_CBR: case O_DIVX: case O_UDIVX: case O_MULHSX:
    case O_MULHUX: case O_MULI: case O_I2F: case O_F2I: case O_F2F:
        return 1;
    }
    return 0;
}

static void use_slot(Ins *i, int slot, int bmem)
{
    i->bmem = bmem;
    i->mk = MK_SLOT;
    i->slot = slot;
    i->disp = 0;
}

static int operand_slot(int v, int ty)
{
    /* the operand must have the size of the operation */
    return fn->type[v] == ty ? slot_if_spilled(v) : 0;
}

static void spill_leaves(Ins *i)
{
    int s;

    if (i->b && (i->op == O_I2F || i->op == O_F2F) && takes_memory(i)
        && (s = slot_if_spilled(i->b)) != 0) {
        i->b = 0;
        use_slot(i, s, 1);
    }
    if (i->xa)
        spill_leaves(i->xa);
    if (i->xb)
        spill_leaves(i->xb);
}

static void rewrite(Ins *i)
{
    int s, d, *u[MAX_USES], n, k, j, t, v, from[MAX_USES], to[MAX_USES], nt;
    Ins *m;

    if (i->op == O_COPY && i->ty != F80) {
        s = slot_if_spilled(i->a);
        d = slot_if_spilled(i->dst);
        if (!s && !d)
            return;
        if (s && d) {
            if (s != d) {
                t = spill_temp(i->ty);
                insert_before(i, slot_access(O_LOAD, i->ty, t, s));
                insert_before(i, slot_access(O_STORE, i->ty, t, d));
            }
        } else if (s) {
            insert_before(i, slot_access(O_LOAD, i->ty, i->dst, s));
        } else {
            insert_before(i, slot_access(O_STORE, i->ty, i->a, d));
        }
        remove_ins(i);
        return;
    }
    if (i->op == O_ICONST && fits32(i->imm)
        && (d = slot_if_spilled(i->dst)) != 0) {
        m = slot_access(O_STORE, i->ty, 0, d);
        m->bimm = 1;
        m->imm = i->imm;
        insert_before(i, m);
        remove_ins(i);
        return;
    }
    spill_leaves(i);
    /* use slots directly where the instruction can */
    if (i->b && takes_memory(i)) {
        t = i->op == O_I2F || i->op == O_F2I || i->op == O_F2F ? i->cc
            : i->ty;
        s = operand_slot(i->b, t);
        if (s) {
            i->b = 0;
            use_slot(i, s, 1);
        }
    }
    if (!i->bmem && i->ty < F32 && (i->op == O_SET || i->op == O_CBR)
        && i->a && (s = operand_slot(i->a, i->ty)) != 0) {
        i->a = 0;
        use_slot(i, s, 2);
    }
    if (i->tied && !i->bmem && i->ty < F32 && i->op != O_MUL
        && (s = operand_slot(i->dst, i->ty)) != 0) {
        i->a = i->dst = 0;
        use_slot(i, s, 2);
    }
    /* everything else goes through new registers with short lives */
    nt = 0;
    n = add_uses(i, u, 0);
    for (k = 0; k < n; k++) {
        v = *u[k];
        s = slot_if_spilled(v);
        if (!s)
            continue;
        for (j = 0; j < nt && from[j] != v; j++)
            ;
        if (j == nt) {
            from[nt] = v;
            to[nt] = spill_temp(fn->type[v]);
            insert_before(i, slot_access(O_LOAD, fn->type[v], to[nt], s));
            nt++;
        }
        *u[k] = to[j];
    }
    s = i->dst ? slot_if_spilled(i->dst) : 0;
    if (s) {
        v = i->dst;
        for (j = 0; j < nt && from[j] != v; j++)
            ;
        i->dst = i->tied && j < nt ? to[j] : spill_temp(fn->type[v]);
        insert_after(i, slot_access(O_STORE, fn->type[v], i->dst, s));
    }
}

static void *zeroed(size_t n, size_t size)
{
    void *p;

    p = calloc(n, size);
    if (!p)
        die("out of memory");
    return p;
}

static int allocate(void)
{
    int round, spilled, k, v, j, n, *u[MAX_USES];
    size_t size;
    Ins *i, *next;
    char *temps;

    spilled = 1;
    for (round = 0; spilled && round < 30; round++) {
        nregs_ = fn->nvregs;
        size = (size_t)nregs_ + 1;
        degree = zeroed(size, sizeof *degree);
        alias = zeroed(size, sizeof *alias);
        color = zeroed(size, sizeof *color);
        where = zeroed(size, sizeof *where);
        adj = zeroed(size, sizeof *adj);
        moves = zeroed(size, sizeof *moves);
        cost = zeroed(size, sizeof *cost);
        stack = zeroed(size, sizeof *stack);
        stamp = zeroed(size, sizeof *stamp);
        spill_slot = zeroed(size, sizeof *spill_slot);
        temps = zeroed(size, 1);
        memcpy(temps, fn->var, size - 1);
        pairs_cap = 4096;
        pairs = zeroed((size_t)pairs_cap, sizeof *pairs);
        npairs = 0;
        nlinks = nmoves = nstack = ntodo = nfreeze = nwork_move = 0;
        stamp_now = 0;
        for (v = 1; v < NHARD; v++)
            degree[v] = FOREVER;
        build_graph();
        if (npairs < MAX_EDGES) {
            simplify_graph();
            spilled = assign_colors();
        }
        if (npairs >= MAX_EDGES) {
            /* edges are missing, perhaps only since registers were joined */
            spilled = 1;
            round = 100;              /* give up */
        }
        memcpy(fn->var, temps, size - 1);
        for (v = NHARD; v < nregs_ && spilled; v++)
            if (where[v] == AT_SPILLED && fn->var[v])
                round = 100;          /* no use trying again */
        for (k = 0; k < fn->nblocks && round < 100; k++)
            for (i = fn->block[k]->first; i; i = next) {
                next = i->next;
                if (spilled) {
                    rewrite(i);
                    continue;
                }
                n = add_uses(i, u, 0);
                for (j = 0; j < n; j++)
                    if (*u[j] >= NHARD && in_graph(*u[j]))
                        *u[j] = color[representative(*u[j])];
                if (i->dst >= NHARD && in_graph(i->dst))
                    i->dst = color[representative(i->dst)];
            }
        free(degree);
        free(alias);
        free(color);
        free(where);
        free(adj);
        free(moves);
        free(cost);
        free(stack);
        free(stamp);
        free(spill_slot);
        free(temps);
        free(pairs);
    }
    return !spilled;
}

/* ---- output ---- */

static const char *const names[4][17] = {
    {"", "%al", "%cl", "%dl", "%bl", "%spl", "%bpl", "%sil", "%dil",
     "%r8b", "%r9b", "%r10b", "%r11b", "%r12b", "%r13b", "%r14b", "%r15b"},
    {"", "%ax", "%cx", "%dx", "%bx", "%sp", "%bp", "%si", "%di",
     "%r8w", "%r9w", "%r10w", "%r11w", "%r12w", "%r13w", "%r14w", "%r15w"},
    {"", "%eax", "%ecx", "%edx", "%ebx", "%esp", "%ebp", "%esi", "%edi",
     "%r8d", "%r9d", "%r10d", "%r11d", "%r12d", "%r13d", "%r14d", "%r15d"},
    {"", "%rax", "%rcx", "%rdx", "%rbx", "%rsp", "%rbp", "%rsi", "%rdi",
     "%r8", "%r9", "%r10", "%r11", "%r12", "%r13", "%r14", "%r15"}
};

static const int saved[] = {RBX, RBP, R12, R13, R14, R15};
static long frame, args_at;
static int return_label;

static int literal(const void *bytes, int size)
{
    Literal *l;

    for (l = literals; l; l = l->next)
        if (l->size == size && memcmp(l->bytes, bytes, (size_t)size) == 0)
            return l->label;
    l = xalloc(sizeof *l);
    memcpy(l->bytes, bytes, (size_t)size);
    l->size = size;
    l->label = new_label();
    l->next = literals;
    literals = l;
    return l->label;
}

static int float_literal(int ty, long double v)
{
    float f;
    double d;
    char b[16];

    if (ty == F32) {
        f = (float)v;
        return literal(&f, 4);
    }
    if (ty == F64) {
        d = (double)v;
        return literal(&d, 8);
    }
    memset(b, 0, sizeof b);
    memcpy(b, &v, 10);
    return literal(b, 16);
}

void generate_literals(void)
{
    Literal *l, *list, *next;
    int k;

    list = NULL;
    for (l = literals; l; l = next) {
        next = l->next;
        l->next = list;
        list = l;
    }
    literals = NULL;
    if (list)
        emit("\t.section .rodata\n");
    for (l = list; l; l = l->next) {
        emit("\t.align %d\n.L%d:\t.byte ", l->size, l->label);
        for (k = 0; k < l->size; k++)
            emit(k ? ",%d" : "%d", l->bytes[k]);
        emit("\n");
    }
}

static void reg(int r, int size)
{
    if (r >= XMM0)
        emit("%%xmm%d", r - XMM0);
    else
        emit("%s", names[size == 1 ? 0 : size == 2 ? 1 : size == 4 ? 2 : 3]
             [r]);
}

static int type_bytes(int ty)
{
    return ty == I32 || ty == F32 ? 4 : 8;
}

static void memory(const Ins *i, int ty)
{
    long off;

    switch (i->mk) {
    case MK_SYM:
        mention(i->sym);
        emit("%s", i->sym->label);
        if (i->disp)
            emit("%+ld", i->disp);
        emit("(%%rip)");
        return;
    case MK_CONST:
        emit(".L%d(%%rip)", float_literal(ty, i->fnum));
        return;
    case MK_TABLE:
        emit(".L%d(%%rip)", (int)i->imm);
        return;
    case MK_SLOT: off = i->disp + fn->slot[i->slot].offset; break;
    case MK_ARG: off = i->disp + args_at; break;
    default: off = i->disp;
    }
    if (off)
        emit("%ld", off);
    emit("(%s", i->mk == MK_REG ? names[3][i->base] : "%rsp");
    if (i->index) {
        emit(",%s", names[3][i->index]);
        if (i->scale > 1)
            emit(",%d", i->scale);
    }
    emit(")");
}

/* the operand b, with the size of type ty */
static void source(const Ins *i, int ty)
{
    if (i->bimm)
        emit("$%ld", i->imm);
    else if (i->bmem == 1)
        memory(i, ty);
    else
        reg(i->b, type_bytes(ty));
}

static void target(const Ins *i)
{
    if (i->bmem == 2)
        memory(i, i->ty);
    else
        reg(i->dst, type_bytes(i->ty));
    emit("\n");
}

static long x87_offset(int v)
{
    int s;

    s = x87_slot_of(v);
    return fn->slot[s].offset;
}

static void use_x87_slot(int v)
{
    int s;

    s = x87_slot_of(v);               /* may move the table */
    fn->slot[s].used = 1;
}

static const char *suffix(int ty)
{
    static const char *const s[] = {"l", "q", "ss", "sd", "t"};

    return s[ty];
}

/* name source, target */
static void operation(const char *name, const Ins *i)
{
    emit("\t%s%s ", name, suffix(i->ty));
    source(i, i->ty);
    emit(", ");
    target(i);
}

/* Evaluate a long double onto the x87 stack. */
static void x87(const Ins *i);

static void x87_push(const Ins *child, int v)
{
    if (child)
        x87(child);
    else
        emit("\tfldt %ld(%%rsp)\n", x87_offset(v));
}

static void x87_const(long double v)
{
    double d;
    float f;
    const char *op;

    op = NULL;
    if (v == 1.0L)
        op = "fld1";
    else if (v == 0.0L && 1.0L / v > 0.0L)
        op = "fldz";
    if (op) {
        emit_line("%s", op);
        return;
    }
    f = 0.0F;
    if (v < 1e30L && v > -1e30L && (v > 1e-30L || v < -1e-30L))
        f = (float)v;
    if (f == v && f != 0.0F) {        /* not -0.0L */
        emit("\tflds .L%d(%%rip)\n", literal(&f, 4));
        return;
    }
    d = 0.0;
    if (v < 1e300L && v > -1e300L && (v > 1e-300L || v < -1e-300L))
        d = (double)v;
    if (d == v && d != 0.0)
        emit("\tfldl .L%d(%%rip)\n", literal(&d, 8));
    else
        emit("\tfldt .L%d(%%rip)\n", float_literal(F80, v));
}

static void x87(const Ins *i)
{
    static const char *const from_reg[] = {
        "movl", "movq", "movss", "movsd"
    };
    static const char *const push[] = {"fildl", "fildq", "flds", "fldl"};

    switch (i->op) {
    case O_FCONST:
        x87_const(i->fnum);
        return;
    case O_LOAD:
        emit("\tfldt ");
        memory(i, F80);
        emit("\n");
        return;
    case O_I2F:
    case O_F2F:
        if (i->bmem) {
            emit("\t%s ", push[i->cc]);
            memory(i, i->cc);
            emit("\n");
        } else {
            emit("\t%s ", from_reg[i->cc]);
            reg(i->b, type_bytes(i->cc));
            emit(", -8(%%rsp)\n\t%s -8(%%rsp)\n", push[i->cc]);
        }
        return;
    }
    x87_push(i->xa, i->a);
    if (i->op == O_FNEG) {
        emit_line("fchs");
        return;
    }
    if (i->op == O_COPY)
        return;
    x87_push(i->xb, i->b);
    emit_line(i->op == O_FADD ? "faddp" : i->op == O_FSUB ? "fsubrp"
              : i->op == O_FMUL ? "fmulp" : "fdivrp");
}

static void x87_to_int(const Ins *i)
{
    const char *r;

    x87_push(i->xa, i->a);
    r = names[3][i->dst];
    emit_line("fnstcw -2(%%rsp)");
    emit_line("movzwl -2(%%rsp), %s", names[2][i->dst]);
    emit_line("orl $0xc00, %s", names[2][i->dst]);
    emit_line("movw %s, -4(%%rsp)", names[1][i->dst]);
    emit_line("fldcw -4(%%rsp)");
    emit_line("fistpq -16(%%rsp)");
    emit_line("fldcw -2(%%rsp)");
    emit_line("movq -16(%%rsp), %s", r);
}

static void load_ins(const Ins *i)
{
    const char *op;
    int size;

    size = 4;
    switch (i->mt) {
    case T_SCHAR: op = "movsbl"; break;
    case T_UCHAR: op = "movzbl"; break;
    case T_SHORT: op = "movswl"; break;
    case T_USHORT: op = "movzwl"; break;
    case T_INT:
        op = "movl";
        if (i->ty == I64) {
            op = "movslq";
            size = 8;
        }
        break;
    case T_UINT: op = "movl"; break;
    case T_FLOAT: op = "movss"; break;
    case T_DOUBLE: op = "movsd"; break;
    case M_16: op = "movups"; break;
    default:
        op = "movq";
        size = 8;
    }
    emit("\t%s ", op);
    memory(i, i->ty);
    emit(", ");
    reg(i->dst, size);
    emit("\n");
}

static void store_ins(const Ins *i)
{
    const char *op;
    int size;
    long v;

    size = mem_size(i->mt);
    if (i->ty == F80) {
        x87_push(i->xa, i->a);
        emit("\tfstpt ");
        memory(i, F80);
        emit("\n");
        return;
    }
    switch (i->mt) {
    case T_FLOAT: op = "movss"; break;
    case T_DOUBLE: op = "movsd"; break;
    case M_16: op = "movups"; break;
    default:
        op = size == 1 ? "movb" : size == 2 ? "movw" : size == 4 ? "movl"
            : "movq";
    }
    emit("\t%s ", op);
    if (i->bimm) {
        v = i->imm;
        if (size == 1)
            v &= 255;
        else if (size == 2)
            v &= 65535;
        emit("$%ld", v);
    } else {
        reg(i->b, size);
    }
    emit(", ");
    memory(i, i->ty);
    emit("\n");
}

static void constant_ins(const Ins *i)
{
    long v;

    v = i->ty == I32 ? i->imm & 0xffffffffL : i->imm;
    if (v == 0)
        emit("\txorl %s, %s\n", names[2][i->dst], names[2][i->dst]);
    else if (v > 0 && v <= 0xffffffffL)
        emit("\tmovl $%ld, %s\n", v, names[2][i->dst]);
    else if (fits32(v))
        emit("\tmovq $%ld, %s\n", v, names[3][i->dst]);
    else
        emit("\tmovabsq $%ld, %s\n", v, names[3][i->dst]);
}

/* Compare.  Floating operands are swapped, b with a, because then "above"
 * means a < b and is false for unordered ones. */
static void print_compare(const Ins *i)
{
    if (i->ty == F80) {
        x87_push(i->xa, i->a);
        x87_push(i->xb, i->b);
        emit_line("fucomip %%st(1), %%st");
        emit_line("fstp %%st(0)");
        return;
    }
    if (i->ty >= F32) {
        emit("\tucomi%s ", suffix(i->ty));
        source(i, i->ty);
        emit(", ");
        reg(i->a, 8);
        emit("\n");
        return;
    }
    if (i->bimm && i->imm == 0 && !i->bmem && !i->mark) {
        emit("\ttest%s ", suffix(i->ty));
        reg(i->a, type_bytes(i->ty));
        emit(", ");
        reg(i->a, type_bytes(i->ty));
        emit("\n");
        return;
    }
    if (i->mark && i->bmem == 1) {    /* test has it the other way */
        emit("\ttest%s ", suffix(i->ty));
        reg(i->a, type_bytes(i->ty));
        emit(", ");
        memory(i, i->ty);
        emit("\n");
        return;
    }
    emit("\t%s%s ", i->mark ? "test" : "cmp", suffix(i->ty));
    source(i, i->ty);
    emit(", ");
    if (i->bmem == 2)
        memory(i, i->ty);
    else
        reg(i->a, type_bytes(i->ty));
    emit("\n");
}

static const char *cc_name(int cc)
{
    static const char *const s[] = {
        "e", "ne", "l", "ge", "le", "g", "b", "ae", "be", "a"
    };

    return s[cc];
}

static void set_ins(const Ins *i)
{
    int l;

    print_compare(i);
    if (i->ty >= F32 && (i->cc == CC_EQ || i->cc == CC_NE)) {
        l = new_label();              /* moves leave the flags alone */
        emit_line("movl $%d, %s", i->cc == CC_NE, names[2][i->dst]);
        emit_line("jne .L%d", l);
        emit_line("jp .L%d", l);
        emit_line("movl $%d, %s", i->cc == CC_EQ, names[2][i->dst]);
        emit_label(l);
        return;
    }
    emit_line("set%s %s", i->ty < F32 ? cc_name(i->cc)
              : i->cc == CC_LT ? "a" : "ae", names[0][i->dst]);
    emit_line("movzbl %s, %s", names[0][i->dst], names[2][i->dst]);
}

static void repmovs_ins(const Ins *i)
{
    emit_line("movl $%ld, %%ecx", i->imm / 8);
    emit_line("rep movsq");
    if (i->imm % 8) {
        emit_line("movl $%ld, %%ecx", i->imm % 8);
        emit_line("rep movsb");
    }
}

static void vasave_ins(const Ins *i)
{
    static const int regs[] = {RDI, RSI, RDX, RCX, R8, R9};
    long at;
    int k, l;

    at = fn->slot[i->slot].offset;
    for (k = 0; k < 6; k++)
        emit_line("movq %s, %ld(%%rsp)", names[3][regs[k]], at + k * 8);
    l = new_label();
    emit_line("testb %%al, %%al");
    emit_line("je .L%d", l);
    for (k = 0; k < 8; k++)
        emit_line("movups %%xmm%d, %ld(%%rsp)", k, at + 48 + k * 16);
    emit_label(l);
}

static void leave_function(const char *used)
{
    int k;

    if (frame)
        emit_line("addq $%ld, %%rsp", frame);
    for (k = 5; k >= 0; k--)
        if (used[saved[k]])
            emit_line("popq %s", names[3][saved[k]]);
    emit_line("ret");
}

/* Where a jump to b really leads: past blocks that do nothing. */
static Block *destination(Block *b)
{
    int n;
    Ins *i;

    for (n = 0; n < 100; n++) {
        for (i = b->first; i->op == O_COPY && i->dst == i->a && i->ty != F80;
             i = i->next)
            ;
        if (i->op != O_JMP)
            break;
        b = i->t;
    }
    return b;
}

/* copy d <- a followed by d += b makes a lea */
static int three_operand_add(const Ins *i)
{
    const Ins *n;

    n = i->next;
    if (i->ty >= F32 || !n || n->op != O_ADD || n->ty != i->ty || n->bmem
        || n->dst != i->dst || (!n->bimm && n->b == i->dst))
        return 0;
    emit("\tlea%s ", suffix(i->ty));
    if (n->bimm)
        emit("%ld(%s), ", n->imm, names[3][i->a]);
    else
        emit("(%s,%s), ", names[3][i->a], names[3][n->b]);
    target(i);
    return 1;
}

static void branch_ins(const Ins *i, const Block *next, const int *label)
{
    Block *t, *f;

    t = i->t;
    f = i->f;
    print_compare(i);
    if (i->ty >= F32 && (i->cc == CC_EQ || i->cc == CC_NE)) {
        if (i->cc == CC_NE) {
            emit_line("jne .L%d", label[t->id]);
            emit_line("jp .L%d", label[t->id]);
        } else {
            emit_line("jne .L%d", label[f->id]);
            emit_line("jp .L%d", label[f->id]);
            f = t;
        }
        if (f != next)
            emit_line("jmp .L%d", label[f->id]);
        return;
    }
    if (t == next) {
        if (i->ty >= F32)
            emit_line("j%s .L%d", i->cc == CC_LT ? "be" : "b",
                      label[f->id]);
        else
            emit_line("j%s .L%d", cc_name(invert_cc(i->cc)),
                      label[f->id]);
        return;
    }
    if (i->ty >= F32)
        emit_line("j%s .L%d", i->cc == CC_LT ? "a" : "ae", label[t->id]);
    else
        emit_line("j%s .L%d", cc_name(i->cc), label[t->id]);
    if (f != next)
        emit_line("jmp .L%d", label[f->id]);
}

static void print_ins(Ins *i, const char *used, const Block *next,
                      const int *label)
{
    static const char *const float_ops[] = {"add", "sub", "mul", "div"};
    unsigned long mask[2];
    unsigned m4[4];
    const char *op;
    int k;

    if (i->ty == F80 && i->op >= O_COPY && i->op <= O_F2F
        && i->op != O_F2I) {          /* a value */
        x87(i);
        emit("\tfstpt %ld(%%rsp)\n", x87_offset(i->dst));
        return;
    }
    op = NULL;
    switch (i->op) {
    case O_ICONST:
        constant_ins(i);
        return;
    case O_FCONST:
        if (i->fnum == 0.0L && 1.0L / i->fnum > 0.0L)
            emit_line("xorps %%xmm%d, %%xmm%d", i->dst - XMM0,
                      i->dst - XMM0);
        else
            emit("\tmov%s .L%d(%%rip), %%xmm%d\n", suffix(i->ty),
                 float_literal(i->ty, i->fnum), i->dst - XMM0);
        return;
    case O_COPY:
        if (i->a != i->dst) {
            emit(i->ty >= F32 ? "\tmovaps " : "\tmov%s ", suffix(i->ty));
            reg(i->a, type_bytes(i->ty));
            emit(", ");
            target(i);
        }
        return;
    case O_LEA:
        if (i->mk == MK_REG && !i->index && !i->disp) {
            emit("\tmov%s ", suffix(i->ty));
            reg(i->base, type_bytes(i->ty));
        } else {
            emit("\tlea%s ", suffix(i->ty));
            memory(i, i->ty);
        }
        emit(", ");
        target(i);
        return;
    case O_LOAD:
        load_ins(i);
        return;
    case O_STORE:
        store_ins(i);
        return;
    case O_ADD: op = "add"; break;
    case O_SUB: op = "sub"; break;
    case O_AND: op = "and"; break;
    case O_OR: op = "or"; break;
    case O_XOR: op = "xor"; break;
    case O_MUL: op = "imul"; break;
    case O_SHL: op = "shl"; break;
    case O_SHR: op = "shr"; break;
    case O_SAR: op = "sar"; break;
    case O_MULI:
        emit("\timul%s $%ld, ", suffix(i->ty), i->imm);
        source(i, i->ty);
        emit(", ");
        target(i);
        return;
    case O_NEG:
    case O_NOT:
        emit("\t%s%s ", i->op == O_NEG ? "neg" : "not", suffix(i->ty));
        target(i);
        return;
    case O_SEXT8:
    case O_ZEXT8:
        emit_line("mov%sbl %s, %s", i->op == O_SEXT8 ? "s" : "z",
                  names[0][i->a], names[2][i->dst]);
        return;
    case O_SEXT16:
    case O_ZEXT16:
        emit_line("mov%swl %s, %s", i->op == O_SEXT16 ? "s" : "z",
                  names[1][i->a], names[2][i->dst]);
        return;
    case O_SEXT32:
        if (i->a == RAX && i->dst == RAX)
            emit_line("cltq");
        else
            emit_line("movslq %s, %s", names[2][i->a], names[3][i->dst]);
        return;
    case O_ZEXT32:
        emit_line("movl %s, %s", names[2][i->a], names[2][i->dst]);
        return;
    case O_BITS:
        if (i->ty == I64)
            emit_line("movq %%xmm%d, %s", i->a - XMM0, names[3][i->dst]);
        else
            emit_line("movq %s, %%xmm%d", names[3][i->a], i->dst - XMM0);
        return;
    case O_SQRT:
        emit_line("sqrtsd %%xmm%d, %%xmm%d", i->a - XMM0, i->dst - XMM0);
        return;
    case O_FADD:
    case O_FSUB:
    case O_FMUL:
    case O_FDIV:
        op = float_ops[i->op - O_FADD];
        break;
    case O_FNEG:
        if (i->ty == F32) {
            for (k = 0; k < 4; k++)
                m4[k] = 0x80000000U;
            k = literal(m4, 16);
        } else {
            mask[0] = mask[1] = 1UL << 63;
            k = literal(mask, 16);
        }
        emit_line("xorps .L%d(%%rip), %%xmm%d", k, i->dst - XMM0);
        return;
    case O_I2F:
        emit("\txorps %%xmm%d, %%xmm%d\n", i->dst - XMM0, i->dst - XMM0);
        emit("\tcvtsi2%s%s ", suffix(i->ty), suffix(i->cc));
        source(i, i->cc);
        emit(", ");
        target(i);
        return;
    case O_F2I:
        if (i->cc == F80) {
            x87_to_int(i);
            return;
        }
        emit("\tcvtt%s2siq ", suffix(i->cc));
        source(i, i->cc);
        emit(", %s\n", names[3][i->dst]);
        return;
    case O_F2F:
        if (i->cc == F80) {
            x87_push(i->xa, i->a);
            emit_line("fstp%s -8(%%rsp)", i->ty == F32 ? "s" : "l");
            emit("\tmov%s -8(%%rsp), ", suffix(i->ty));
            target(i);
            return;
        }
        emit("\tcvt%s2%s ", suffix(i->cc), suffix(i->ty));
        source(i, i->cc);
        emit(", ");
        target(i);
        return;
    case O_FCMP:
        op = i->cc == CC_EQ ? "cmpeq" : "cmpneq";
        break;
    case O_MOVMASK:
        emit_line("movd %%xmm%d, %s", i->a - XMM0, names[2][i->dst]);
        return;
    case O_SET:
        set_ins(i);
        return;
    case O_DIVX:
    case O_MULHSX:
        if (i->op == O_DIVX)
            emit_line(i->ty == I64 ? "cqto" : "cltd");
        emit("\ti%s%s ", i->op == O_DIVX ? "div" : "mul", suffix(i->ty));
        source(i, i->ty);
        emit("\n");
        return;
    case O_UDIVX:
    case O_MULHUX:
        if (i->op == O_UDIVX)
            emit_line("xorl %%edx, %%edx");
        emit("\t%s%s ", i->op == O_UDIVX ? "div" : "mul", suffix(i->ty));
        source(i, i->ty);
        emit("\n");
        return;
    case O_REPMOVS:
        repmovs_ins(i);
        return;
    case O_VASAVE:
        vasave_ins(i);
        return;
    case O_CALL:
        if (i->call->fn) {
            mention(i->call->fn);
            emit_line("call %s", i->call->fn->label);
        } else {
            emit_line("call *%s", names[3][i->a]);
        }
        if (i->dst)
            emit_line("fstpt %ld(%%rsp)",
                      x87_offset(i->dst));
        else if (i->call->f80)
            emit_line("fstp %%st(0)");
        return;
    case O_JMP:
        if (i->t != next)
            emit_line("jmp .L%d", label[i->t->id]);
        return;
    case O_CBR:
        branch_ins(i, next, label);
        return;
    case O_JTAB:
        emit_line("jmp *(%s,%s,8)", names[3][i->b], names[3][i->a]);
        return;
    case O_RET:
        if (i->ty == F80 && (i->xa || i->a))
            x87_push(i->xa, i->a);
        if (!return_label)
            leave_function(used);
        else if (next)
            emit_line("jmp .L%d", return_label);
        return;
    }
    if (i->op >= O_SHL && i->op <= O_SAR && !i->bimm) {
        emit("\t%s%s %%cl, ", op, suffix(i->ty));
        target(i);
        return;
    }
    if (i->op == O_ADD && i->bimm && (i->imm == 1 || i->imm == -1)) {
        emit("\t%s%s $1, ", i->imm == 1 ? "add" : "sub", suffix(i->ty));
        target(i);
        return;
    }
    operation(op, i);
}

static void note_registers(const Ins *i, char *used, int *calls, int *nret)
{
    int k;

    if (i->dst > 0 && i->dst < NHARD)
        used[i->dst] = 1;
    if (i->op == O_CALL)
        *calls = 1;
    if (i->op == O_RET)
        ++*nret;
    if (i->mk == MK_SLOT)
        fn->slot[i->slot].used = 1;
    for (k = 0; k < 2; k++)
        if (k ? i->xb != NULL : i->xa != NULL)
            note_registers(k ? i->xb : i->xa, used, calls, nret);
}

static void note_x87_slots(const Ins *i)
{
    if (i->dst >= NHARD)
        use_x87_slot(i->dst);
    if (i->a >= NHARD)
        use_x87_slot(i->a);
    if (i->b >= NHARD)
        use_x87_slot(i->b);
    if (i->xa)
        note_x87_slots(i->xa);
    if (i->xb)
        note_x87_slots(i->xb);
}

static void print_function(void)
{
    char used[NHARD];
    int *label, k, j, pushes, calls, nret, n;
    Block **list, *b;
    Ins *i;
    Slot *s;

    /* jump past empty blocks and drop what cannot be reached any more */
    for (k = 0; k < fn->nblocks; k++) {
        i = fn->block[k]->last;
        if (i->t)
            i->t = destination(i->t);
        if (i->f)
            i->f = destination(i->f);
        if (i->op == O_CBR && i->t == i->f) {
            i = raw(O_JMP, 0, 0, 0, 0);
            i->t = fn->block[k]->last->t;
            remove_ins(fn->block[k]->last);
            append(fn->block[k], i);
        }
        for (j = 0; j < i->ntargets; j++)
            i->targets[j] = destination(i->targets[j]);
    }
    find_order();
    list = fn->block;
    n = fn->nblocks;

    memset(used, 0, sizeof used);
    calls = nret = 0;
    for (k = 1; k < fn->nslots; k++)
        fn->slot[k].used = 0;
    for (k = 0; k < n; k++)
        for (i = list[k]->first; i; i = i->next) {
            note_registers(i, used, &calls, &nret);
            note_x87_slots(i);
        }
    frame = (fn->outgoing + 15) / 16 * 16;
    for (j = 16; j >= 8; j -= 8)
        for (k = 1; k < fn->nslots; k++) {
            s = &fn->slot[k];
            if (!s->used || s->align != j)
                continue;
            frame = (frame + j - 1) / j * j;
            s->offset = frame;
            frame += s->size;
        }
    pushes = 0;
    for (k = 0; k < 6; k++)
        pushes += used[saved[k]];
    if (frame || calls)
        while ((8 + pushes * 8 + frame) % 16)
            frame++;
    args_at = frame + pushes * 8 + 8;
    return_label = nret > 1 && pushes + (frame > 0) > 1 ? new_label() : 0;

    label = ir_alloc((size_t)(n + 1) * sizeof *label);
    for (k = 0; k < n; k++)
        label[k] = new_label();
    function_header(fn->src->sym);
    for (k = 0; k < 6; k++)
        if (used[saved[k]])
            emit_line("pushq %s", names[3][saved[k]]);
    if (frame)
        emit_line("subq $%ld, %%rsp", frame);
    for (k = 0; k < n; k++) {
        b = k + 1 < n ? list[k + 1] : NULL;
        if (k > 0)
            emit_label(label[k]);
        for (i = list[k]->first; i; i = i->next) {
            if (i->op == O_COPY && i->a != i->dst && three_operand_add(i)) {
                i = i->next;
                continue;
            }
            print_ins(i, used, b, label);
        }
    }
    if (return_label) {
        emit_label(return_label);
        leave_function(used);
    }
    function_end(fn->src->sym);
    for (k = 0; k < n; k++) {
        i = list[k]->last;
        if (i->op != O_JTAB)
            continue;
        emit("\t.section .rodata\n\t.align 8\n.L%d:\n", (int)i->imm);
        for (j = 0; j < i->ntargets; j++)
            emit_line(".quad .L%d", label[i->targets[j]->id]);
        emit("\t.text\n");
    }
}

int generate(void)
{
    select_code();
    remove_unused();
    if (!allocate())
        return 0;
    print_function();
    return 1;
}
