/* ir.c - from trees to basic blocks, and inlining.
 *
 * Every local object starts out as a stack slot; opt.c moves to registers
 * what can live there.  Values that depend on control flow (?:, &&) use
 * virtual registers that are assigned more than once, marked in fn->var,
 * until opt.c puts the function in SSA form.
 *
 * Functions here that create a value must not be called twice in one
 * argument list: the order would depend on the compiler that compiled us,
 * and with it the output. */
#include <stdlib.h>
#include <string.h>
#include "ir.h"

#define CHUNK 65536UL
#define MAX_INLINE 40         /* instructions */
#define MAX_INLINE_FRAME 256
#define MAX_CODE 60000        /* stop inlining in functions beyond this */

struct Chunk {
    struct Chunk *next;
    double align;
};

typedef struct Place {
    int base;
    long disp;
} Place;

struct Target {
    int label;
    Block *block;
    struct Target *next;
};

Fn *fn;
static Block *cur;
static struct Target *targets[256];
static int hidden;            /* slot of the struct return pointer */
static int named_gp, named_fp;
static long named_stack;
static int save_slot;

static int expr(Node *n);
static void branch(Node *n, Block *t, Block *f);

/* ---- memory, blocks, instructions ---- */

void *ir_alloc(size_t n)
{
    struct Chunk *c;
    size_t size;

    n = (n + 15) / 16 * 16;
    if (n > fn->left) {
        size = n > CHUNK ? n : CHUNK;
        c = calloc(1, sizeof *c + 16 + size);
        if (!c)
            die("out of memory");
        c->next = fn->chunks;
        fn->chunks = c;
        fn->left = size;
    }
    fn->left -= n;
    /* chunks are used from the end, so that `left` says it all */
    return (char *)fn->chunks + (sizeof *c + 15) / 16 * 16 + fn->left;
}

static Fn *new_fn(Func *f)
{
    Fn *n;

    n = calloc(1, sizeof *n);
    if (!n)
        die("out of memory");
    n->src = f;
    n->nvregs = NHARD;
    n->nslots = 1;
    return n;
}

static void free_fn(Fn *f)
{
    struct Chunk *c, *next;

    for (c = f->chunks; c; c = next) {
        next = c->next;
        free(c);
    }
    free(f);
}

static void *grown(void *old, int n, int cap, size_t size)
{
    void *p;

    p = ir_alloc((size_t)cap * size);
    if (n)
        memcpy(p, old, (size_t)n * size);
    return p;
}

int new_vreg(int ty)
{
    int n;

    if (fn->nvregs >= fn->vregs_cap) {
        n = fn->vregs_cap;
        fn->vregs_cap = n ? n * 2 : 128;
        fn->type = grown(fn->type, n, fn->vregs_cap, sizeof *fn->type);
        fn->def = grown(fn->def, n, fn->vregs_cap, sizeof *fn->def);
        fn->var = grown(fn->var, n, fn->vregs_cap, sizeof *fn->var);
    }
    fn->type[fn->nvregs] = ty;
    return fn->nvregs++;
}

int new_slot(long size, int align)
{
    if (fn->nslots >= fn->slots_cap) {
        int n;

        n = fn->slots_cap;
        fn->slots_cap = n ? n * 2 : 16;
        fn->slot = grown(fn->slot, n, fn->slots_cap, sizeof *fn->slot);
    }
    fn->slot[fn->nslots].size = (size + 7) / 8 * 8;
    fn->slot[fn->nslots].align = align < 8 ? 8 : align;
    return fn->nslots++;
}

Block *new_block(void)
{
    Block *b;

    b = ir_alloc(sizeof *b);
    if (fn->nblocks >= fn->blocks_cap) {
        int n;

        n = fn->blocks_cap;
        fn->blocks_cap = n ? n * 2 : 32;
        fn->block = grown(fn->block, n, fn->blocks_cap, sizeof *fn->block);
    }
    b->id = fn->nblocks;
    fn->block[fn->nblocks++] = b;
    return b;
}

Ins *new_ins(int op, int ty, int dst, int a, int b)
{
    Ins *i;

    i = ir_alloc(sizeof *i);
    i->op = op;
    i->ty = ty;
    i->dst = dst;
    i->a = a;
    i->b = b;
    if (dst >= NHARD && !fn->var[dst])
        fn->def[dst] = i;
    return i;
}

void append(Block *b, Ins *i)
{
    i->block = b;
    i->next = NULL;
    i->prev = b->last;
    if (b->last)
        b->last->next = i;
    else
        b->first = i;
    b->last = i;
}

void insert_before(Ins *at, Ins *i)
{
    i->block = at->block;
    i->next = at;
    i->prev = at->prev;
    if (at->prev)
        at->prev->next = i;
    else
        at->block->first = i;
    at->prev = i;
}

void remove_ins(Ins *i)
{
    if (i->prev)
        i->prev->next = i->next;
    else
        i->block->first = i->next;
    if (i->next)
        i->next->prev = i->prev;
    else
        i->block->last = i->prev;
}

/* The vreg of a constant; equal ones share it. */
int constant_value(int op, int ty, Sym *sym, int slot, long imm,
                   long double fnum)
{
    Ins *i;
    unsigned h;
    unsigned long v;
    const char *p;

    if (op == O_ICONST && ty == I32)
        imm = (long)(int)imm;
    h = (unsigned)(op * 31 + ty + slot * 7) + (unsigned)imm * 17
        + (unsigned)((unsigned long)imm >> 32);
    if (sym)                          /* not its address: the order of the
                                       * pool must be the same every time */
        for (p = sym->label; *p; p++)
            h = h * 33 + (unsigned char)*p;
    if (op == O_FCONST) {
        memcpy(&v, &fnum, 8);
        h += (unsigned)(v >> 40) + (unsigned)(v >> 12);
    }
    h = (h ^ h >> 8) & 255;
    for (i = fn->pool[h]; i; i = i->next)
        if (i->op == op && i->ty == ty && i->sym == sym && i->slot == slot
            && i->imm == imm
            && (op != O_FCONST || memcmp(&i->fnum, &fnum, 10) == 0))
            return i->dst;
    i = new_ins(op, ty, new_vreg(ty), 0, 0);
    i->sym = sym;
    i->slot = slot;
    i->imm = imm;
    i->fnum = fnum;
    i->next = fn->pool[h];
    fn->pool[h] = i;
    return i->dst;
}

int iconst(int ty, long v)
{
    return constant_value(O_ICONST, ty, NULL, 0, v, 0.0L);
}

int fconst(int ty, long double v)
{
    float f;
    double d;

    if (ty == F32) {
        f = (float)v;
        v = f;
    } else if (ty == F64) {
        d = (double)v;
        v = d;
    }
    return constant_value(O_FCONST, ty, NULL, 0, 0, v);
}

int *use_of(Ins *i, int k)
{
    if (k == 0)
        return &i->a;
    if (k == 1)
        return &i->b;
    k -= 2;
    if (i->op == O_PHI)
        return k < i->nargs ? &i->args[k] : NULL;
    if (i->call)
        return k < i->call->nargs ? &i->call->arg[k] : NULL;
    return NULL;
}

int mem_size(int mt)
{
    switch (mt) {
    case T_SCHAR:
    case T_UCHAR: return 1;
    case T_SHORT:
    case T_USHORT: return 2;
    case T_INT:
    case T_UINT:
    case T_FLOAT: return 4;
    case T_LDOUBLE:
    case M_16: return 16;
    }
    return 8;
}

/* ---- building ---- */

static Ins *put(int op, int ty, int dst, int a, int b)
{
    Ins *i;

    i = new_ins(op, ty, dst, a, b);
    append(cur, i);
    fn->ncode++;
    return i;
}

static int value(int op, int ty, int a, int b)
{
    int d;

    d = new_vreg(ty);
    put(op, ty, d, a, b);
    return d;
}

static int new_var_reg(int ty)
{
    int v;

    v = new_vreg(ty);
    fn->var[v] = 1;
    return v;
}

static void jump(Block *to)
{
    put(O_JMP, 0, 0, 0, 0)->t = to;
}

/* Jump to `to` and go on there. */
static void enter_block(Block *to)
{
    jump(to);
    cur = to;
}

static void compare_branch(int cc, int ty, int a, int b, Block *t, Block *f)
{
    Ins *i;

    if (t == f) {
        jump(t);
        return;
    }
    i = put(O_CBR, ty, 0, a, b);
    i->cc = cc;
    i->t = t;
    i->f = f;
}

static int compare_value(int cc, int ty, int a, int b)
{
    Ins *i;

    i = put(O_SET, ty, new_vreg(I32), a, b);
    i->cc = cc;
    return i->dst;
}

static int ir_type(const Type *t)
{
    switch (t->kind) {
    case T_FLOAT: return F32;
    case T_DOUBLE: return F64;
    case T_LDOUBLE: return F80;
    case T_CHAR: case T_SCHAR: case T_UCHAR: case T_SHORT: case T_USHORT:
    case T_INT: case T_UINT: return I32;
    }
    return I64;                       /* also addresses of aggregates */
}

static int mem_type(const Type *t)
{
    switch (t->kind) {
    case T_CHAR: return T_SCHAR;
    case T_UINT: return T_INT;
    case T_SCHAR: case T_UCHAR: case T_SHORT: case T_USHORT: case T_INT:
    case T_FLOAT: case T_DOUBLE: case T_LDOUBLE: return t->kind;
    }
    return T_LONG;
}

static int value_type(int mt)
{
    switch (mt) {
    case T_LONG: return I64;
    case T_FLOAT: return F32;
    case T_DOUBLE: return F64;
    case T_LDOUBLE: return F80;
    }
    return I32;
}

static int load(int mt, Place p, int vol)
{
    Ins *i;
    int ty;

    ty = value_type(mt);
    i = put(O_LOAD, ty, new_vreg(ty), p.base, 0);
    i->disp = p.disp;
    i->mt = mt;
    i->vol = vol;
    return i->dst;
}

static void store(int mt, Place p, int v, int vol)
{
    Ins *i;

    i = put(O_STORE, value_type(mt), 0, p.base, v);
    i->disp = p.disp;
    i->mt = mt;
    i->vol = vol;
}

static Place place_at(int base, long disp)
{
    Place p;

    p.base = base;
    p.disp = disp;
    return p;
}

static Place slot_place(int slot)
{
    return place_at(constant_value(O_SLOT, I64, NULL, slot, 0, 0.0L), 0);
}

static Place outgoing(long off)
{
    return place_at(constant_value(O_OUTA, I64, NULL, 0, off, 0.0L), 0);
}

static int add_const(int v, long n)
{
    Ins *d;

    if (n == 0)
        return v;
    d = fn->def[v];
    if (d && !d->block && d->op >= O_SLOT && d->op <= O_OUTA)
        return constant_value(d->op, I64, d->sym, d->slot, d->imm + n,
                              0.0L);
    return value(O_ADD, I64, v, iconst(I64, n));
}

static int place_value(Place p)
{
    return add_const(p.base, p.disp);
}

static int is_volatile(const Type *t)
{
    return (t->quals & Q_VOLATILE) != 0;
}

/* ---- lvalues ---- */

static int sym_address(Sym *s)
{
    if (!s->is_local)
        return constant_value(O_SYM, I64, s, 0, 0, 0.0L);
    if (!s->vreg)
        s->vreg = slot_place(new_slot(type_size(s->type),
                                      type_align(s->type))).base;
    return s->vreg;
}

static Place lvalue(Node *n)
{
    Place p;
    long off;

    off = 0;
    while (n->kind == N_MEMBER) {
        off += n->mem->offset;
        n = n->a;
    }
    if (n->kind == N_VAR) {
        p.base = sym_address(n->sym);
    } else if (n->kind == N_DEREF) {
        n = n->a;
        while (n->kind == N_ADD && n->b->kind == N_NUM) {
            off += n->b->num;
            n = n->a;
        }
        p.base = expr(n);
    } else {
        p.base = expr(n);             /* a struct value */
    }
    p.disp = off;
    return p;
}

static int load_bits(const Member *m, const Type *t, int v, int skip)
{
    int up, down;

    up = 32 - m->bit_width - skip;
    down = 32 - m->bit_width;
    if (up)
        v = value(O_SHL, I32, v, iconst(I32, up));
    if (down)
        v = value(t->kind == T_UINT ? O_SHR : O_SAR, I32, v,
                  iconst(I32, down));
    return v;
}

static int store_bits(const Member *m, const Type *t, Place p, int v,
                      int vol)
{
    unsigned mask;
    int x, old;

    if (m->bit_width == 32) {
        store(T_INT, p, v, vol);
        return v;
    }
    mask = (1U << m->bit_width) - 1;
    x = value(O_AND, I32, v, iconst(I32, (long)mask));
    if (m->bit_off)
        x = value(O_SHL, I32, x, iconst(I32, m->bit_off));
    old = load(T_INT, p, vol);
    old = value(O_AND, I32, old, iconst(I32, (long)~(mask << m->bit_off)));
    store(T_INT, p, value(O_OR, I32, old, x), vol);
    return load_bits(m, t, v, 0);
}

/* The scalars that make up a struct, if they are few and simple. */
static int leaves(const Type *t, long off, int *mt, long *at, int n)
{
    Member *m;

    if (!is_record(t)) {
        if (t->kind == T_ARRAY || t->kind == T_LDOUBLE || n == 4)
            return -1;
        mt[n] = mem_type(t);
        at[n] = off;
        return n + 1;
    }
    if (t->kind == T_UNION)
        return -1;
    for (m = t->rec->members; m && n >= 0; m = m->next)
        n = m->is_bits ? -1 : leaves(m->type, off + m->offset, mt, at, n);
    return n;
}

static void copy_record(const Type *t, int to, int from, int vol)
{
    int mt[4], v[4], n, i;
    long at[4];

    n = vol ? -1 : leaves(t, 0, mt, at, 0);
    if (n < 0) {
        put(O_MEMCPY, 0, 0, to, from)->imm = type_size(t);
        return;
    }
    for (i = 0; i < n; i++)
        v[i] = load(mt[i], place_at(from, at[i]), 0);
    for (i = 0; i < n; i++)
        store(mt[i], place_at(to, at[i]), v[i], 0);
}

/* ---- conversions ---- */

static int from_unsigned(int v, int ty)
{
    Block *pos, *neg, *end;
    int r, t, low;

    r = new_var_reg(ty);
    pos = new_block();
    neg = new_block();
    end = new_block();
    compare_branch(CC_GE, I64, v, iconst(I64, 0L), pos, neg);
    cur = pos;
    put(O_COPY, ty, r, value(O_I2F, ty, v, 0), 0);
    jump(end);
    cur = neg;
    if (ty == F80) {
        t = value(O_I2F, F80, v, 0);
        t = value(O_FADD, F80, t, fconst(F80, 18446744073709551616.0L));
    } else {
        /* halve, keeping a sticky bit for the rounding */
        t = value(O_SHR, I64, v, iconst(I32, 1L));
        low = value(O_AND, I64, v, iconst(I64, 1L));
        t = value(O_OR, I64, t, low);
        t = value(O_I2F, ty, t, 0);
        t = value(O_FADD, ty, t, t);
    }
    put(O_COPY, ty, r, t, 0);
    jump(end);
    cur = end;
    return r;
}

static int to_unsigned(int v, int ty)
{
    Block *small, *big, *end;
    int r, t, limit;

    r = new_var_reg(I64);
    small = new_block();
    big = new_block();
    end = new_block();
    limit = fconst(ty, 9223372036854775808.0L);
    compare_branch(CC_LT, ty, v, limit, small, big);
    cur = small;
    put(O_COPY, I64, r, value(O_F2I, I64, v, 0), 0);
    jump(end);
    cur = big;
    t = value(O_F2I, I64, value(O_FSUB, ty, v, limit), 0);
    t = value(O_XOR, I64, t, iconst(I64, (long)(1UL << 63)));
    put(O_COPY, I64, r, t, 0);
    jump(end);
    cur = end;
    return r;
}

static int narrow(int v, const Type *to)
{
    switch (to->kind) {
    case T_CHAR:
    case T_SCHAR: return value(O_SEXT8, I32, v, 0);
    case T_UCHAR: return value(O_ZEXT8, I32, v, 0);
    case T_SHORT: return value(O_SEXT16, I32, v, 0);
    case T_USHORT: return value(O_ZEXT16, I32, v, 0);
    }
    return fn->type[v] == I64 ? value(O_TRUNC, I32, v, 0) : v;
}

static int convert(int v, const Type *from, const Type *to)
{
    int f, t;

    if (to->kind == T_VOID)
        return 0;
    f = ir_type(from);
    t = ir_type(to);
    if (f >= F32 && t >= F32)
        return f == t ? v : value(O_F2F, t, v, 0);
    if (f >= F32) {
        if (to->kind == T_ULONG)
            return to_unsigned(v, f);
        v = value(O_F2I, I64, v, 0);
        return t == I64 ? v : narrow(v, to);
    }
    if (t >= F32) {
        if (from->kind == T_ULONG)
            return from_unsigned(v, t);
        if (from->kind == T_UINT)
            v = value(O_ZEXT32, I64, v, 0);
        return value(O_I2F, t, v, 0);
    }
    if (t == I64) {
        if (f == I64)
            return v;
        return value(from->kind == T_UINT ? O_ZEXT32 : O_SEXT32, I64, v, 0);
    }
    return from->kind == to->kind ? v : narrow(v, to);
}

/* ---- inlining ---- */

/* Copy src, which is in SSA form, into fn.  Calls of the copy get their
 * arguments from call, whose results are assigned; with call NULL this is a
 * plain copy.  Returns the copy of the entry block. */
static Block *copy_code(Fn *src, Call *call, Block *end)
{
    int *v, *slot, i, k, r, arg;
    Block **blk, *b;
    Ins *p, *q;
    Call *c;

    v = ir_alloc((size_t)src->nvregs * sizeof *v);
    slot = ir_alloc((size_t)src->nslots * sizeof *slot);
    blk = ir_alloc((size_t)src->nblocks * sizeof *blk);
    for (i = 1; i < src->nslots; i++)
        slot[i] = src->slot[i].used
            ? new_slot(src->slot[i].size, src->slot[i].align) : 0;
    for (i = 0; i < 256; i++)
        for (p = src->pool[i]; p; p = p->next)
            v[p->dst] = constant_value(p->op, p->ty, p->sym, slot[p->slot],
                                       p->imm, p->fnum);
    for (i = NHARD; i < src->nvregs; i++)
        if (!v[i] && src->def[i])
            v[i] = new_vreg(src->type[i]);
    for (i = 0; i < src->nblocks; i++)
        blk[i] = new_block();
    for (i = 0; i < src->nblocks; i++) {
        b = src->block[i];
        for (p = b->first; p; p = p->next) {
            if (p->op == O_RET && call) {
                for (k = 0; k < call->nres; k++) {
                    arg = 0;
                    for (r = 0; r < p->call->nargs; r++)
                        if (p->call->hard[r] == call->reshard[k])
                            arg = v[p->call->arg[r]];
                    r = fn->type[call->res[k]];
                    if (!arg)
                        arg = r >= F32 ? fconst(r, 0.0L) : iconst(r, 0L);
                    append(blk[i], new_ins(O_COPY, r, call->res[k], arg,
                                           0));
                }
                q = new_ins(O_JMP, 0, 0, 0, 0);
                q->t = end;
                append(blk[i], q);
                continue;
            }
            q = new_ins(p->op, p->ty, v[p->dst], 0, 0);
            if (p->op == O_PARAM && call) {
                for (k = 0; k < call->nargs; k++)
                    if (call->hard[k] == p->imm)
                        q->a = call->arg[k];
                if (!q->a)
                    q->a = p->ty >= F32 ? fconst(p->ty, 0.0L)
                        : iconst(p->ty, 0L);
                q->op = O_COPY;
                if (p->ty != fn->type[q->a])
                    q->op = p->ty == I32 ? O_TRUNC : p->ty == I64
                        ? O_ZEXT32 : O_F2F;
                append(blk[i], q);
                fn->ncode++;
                continue;
            }
            q->a = v[p->a];
            q->b = v[p->b];
            q->cc = p->cc;
            q->mt = p->mt;
            q->vol = p->vol;
            q->disp = p->disp;
            q->imm = p->imm;
            if (p->t)
                q->t = blk[p->t->id];
            if (p->f)
                q->f = blk[p->f->id];
            if (p->ntargets) {
                q->ntargets = p->ntargets;
                q->targets = ir_alloc((size_t)p->ntargets
                                      * sizeof *q->targets);
                for (k = 0; k < p->ntargets; k++)
                    q->targets[k] = blk[p->targets[k]->id];
            }
            if (p->op == O_PHI) {
                q->nargs = p->nargs;
                q->args = ir_alloc((size_t)p->nargs * sizeof *q->args);
                q->from = ir_alloc((size_t)p->nargs * sizeof *q->from);
                for (k = 0; k < p->nargs; k++) {
                    q->args[k] = v[p->args[k]];
                    q->from[k] = blk[p->from[k]->id];
                }
            }
            if (p->call) {
                c = ir_alloc(sizeof *c);
                *c = *p->call;
                c->arg = ir_alloc((size_t)(c->nargs + 1) * sizeof *c->arg);
                c->hard = ir_alloc((size_t)(c->nargs + 1)
                                   * sizeof *c->hard);
                for (k = 0; k < c->nargs; k++) {
                    c->arg[k] = v[p->call->arg[k]];
                    c->hard[k] = p->call->hard[k];
                }
                for (k = 0; k < c->nres; k++) {
                    c->res[k] = v[c->res[k]];
                    fn->def[c->res[k]] = q;
                }
                q->call = c;
            }
            append(blk[i], q);
            fn->ncode++;
        }
    }
    if (src->outgoing > fn->outgoing)
        fn->outgoing = src->outgoing;
    return blk[src->entry->id];
}

static int can_inline(const Call *c)
{
    const Fn *f;

    if (!c->fn || c->stack)
        return 0;
    f = c->fn->code;
    return f && fn->ncode < MAX_CODE;
}

/* Keep a copy of the finished function if it is worth inlining. */
static void keep_for_inlining(void)
{
    Fn *whole, *copy;
    Ins *p;
    int i, n;
    long frame;

    if (fn->no_inline || fn->src->sym->type->variadic)
        return;
    n = 0;
    for (i = 0; i < fn->nblocks; i++)
        for (p = fn->block[i]->first; p; p = p->next)
            if (p->op != O_PARAM && p->op != O_JMP && p->op != O_PHI)
                n += p->op == O_CALL ? 5 : p->op == O_JTAB ? 10 : 1;
    frame = 0;
    for (i = 1; i < fn->nslots; i++)
        if (fn->slot[i].used)
            frame += fn->slot[i].size;
    if (n > MAX_INLINE || frame > MAX_INLINE_FRAME)
        return;
    whole = fn;
    copy = new_fn(NULL);
    fn = copy;
    copy->entry = copy_code(whole, NULL, NULL);
    for (i = 1; i < copy->nslots; i++)
        copy->slot[i].used = 1;
    whole->src->sym->code = copy;
    fn = whole;
}

/* ---- calls ---- */

static int hard_gp(int n)
{
    static const int regs[] = {RDI, RSI, RDX, RCX, R8, R9};

    return regs[n];
}

/* Load eightbyte k of a struct as an argument of class cls. */
static int load_part(int addr, long size, int k, int cls)
{
    long n;
    Place p;

    p = place_at(addr, k * 8L);
    n = size - k * 8;
    if (cls == C_SSE)
        return load(n == 4 ? T_FLOAT : T_DOUBLE, p, 0);
    switch (n) {
    case 1: return value(O_ZEXT32, I64, load(T_UCHAR, p, 0), 0);
    case 2: return value(O_ZEXT32, I64, load(T_USHORT, p, 0), 0);
    case 4: return value(O_ZEXT32, I64, load(T_INT, p, 0), 0);
    }
    return load(T_LONG, p, 0);        /* see loadable */
}

/* If the end of a struct cannot be loaded at once, make a padded copy. */
static int loadable(const Type *t, int addr)
{
    int slot, to;

    switch (type_size(t) % 8) {
    case 0: case 1: case 2: case 4:
        return addr;
    }
    slot = new_slot(type_size(t), 8);
    to = slot_place(slot).base;
    put(O_MEMCPY, 0, 0, to, addr)->imm = type_size(t);
    return to;
}

static void store_part(int addr, long size, int k, int cls, int v)
{
    store(cls == C_INT ? T_LONG : size - k * 8 == 4 ? T_FLOAT : T_DOUBLE,
          place_at(addr, k * 8L), v, 0);
}

static int part_type(long size, int k, int cls)
{
    return cls == C_INT ? I64 : size - k * 8 == 4 ? F32 : F64;
}

/* Is this a call of the library's function of this name, which must be
 * reserved, from double to double? */
static int is_library(const char *name, const Call *c, const Node *n)
{
    return c->fn && strcmp(c->fn->label, name) == 0 && !c->fn->is_static
        && !c->fn->defined && n->type->kind == T_DOUBLE && n->b
        && !n->b->next && n->b->type->kind == T_DOUBLE;
}

static int call(Node *n)
{
    ArgState st;
    ArgLoc *locs;
    Node *a, *f;
    Type *ft, *t;
    Call *c;
    Ins *i;
    Block *end;
    int count, k, j, gp, fp, in_memory, *vals, v, cls[2], parts, addr, root;
    long size;
    Block *fast, *slow;

    count = 0;
    for (a = n->b; a; a = a->next)
        count++;
    locs = ir_alloc((size_t)(count + 1) * sizeof *locs);
    vals = ir_alloc((size_t)(count + 1) * sizeof *vals);
    c = ir_alloc(sizeof *c);
    c->arg = ir_alloc((size_t)(2 * count + 2) * sizeof *c->arg);
    c->hard = ir_alloc((size_t)(2 * count + 2) * sizeof *c->hard);
    in_memory = returns_in_memory(n->type);
    st.gp = in_memory;
    st.fp = 0;
    st.stack = 0;
    for (a = n->b, k = 0; a; a = a->next, k++) {
        locate(a->type, &st, &locs[k]);
        vals[k] = expr(a);
        /* a struct may be changed by a later argument's evaluation only
         * if the behavior is undefined, so its address will do */
        if (is_record(a->type) && locs[k].n)
            vals[k] = loadable(a->type, vals[k]);
    }
    f = n->a;
    ft = f->type->base;
    v = 0;
    if (f->kind == N_ADDR && f->a->kind == N_VAR
        && f->a->sym->kind == S_FUNC)
        c->fn = f->a->sym;
    else
        v = expr(f);
    root = 0;
    end = NULL;
    if (is_library("__math_root", c, n))
        return value(O_SQRT, F64, vals[0], 0);
    if (is_library("sqrt", c, n)) {
        /* there is an instruction for it, but the function must report the
         * error if the argument is negative */
        root = new_var_reg(F64);
        fast = new_block();
        slow = new_block();
        end = new_block();
        compare_branch(CC_LE, F64, fconst(F64, 0.0L), vals[0], fast, slow);
        cur = fast;
        put(O_COPY, F64, root, value(O_SQRT, F64, vals[0], 0), 0);
        jump(end);
        cur = slow;
    }
    gp = fp = 0;
    addr = 0;
    if (is_record(n->type))
        addr = sym_address(n->sym);
    if (in_memory) {
        c->arg[c->nargs] = addr;
        c->hard[c->nargs++] = hard_gp(gp++);
    }
    for (a = n->b, k = 0; a; a = a->next, k++) {
        size = type_size(a->type);
        if (!locs[k].n) {
            if (is_record(a->type))
                put(O_MEMCPY, 0, 0, outgoing(locs[k].off).base, vals[k])
                    ->imm = size;
            else if (ir_type(a->type) == I32) {
                j = value(O_ZEXT32, I64, vals[k], 0);
                store(T_LONG, outgoing(locs[k].off), j, 0);
            } else
                store(mem_type(a->type), outgoing(locs[k].off), vals[k], 0);
            continue;
        }
        for (j = 0; j < locs[k].n; j++) {
            c->arg[c->nargs] = is_record(a->type)
                ? load_part(vals[k], size, j, locs[k].cls[j]) : vals[k];
            c->hard[c->nargs++] = locs[k].cls[j] == C_INT ? hard_gp(gp++)
                : XMM0 + fp++;
        }
    }
    c->nfp = ft->variadic || ft->oldstyle ? fp : -1;
    c->stack = st.stack;
    if (st.stack > fn->outgoing)
        fn->outgoing = st.stack;

    /* results */
    t = n->type;
    parts = 0;
    size = 0;
    if (is_record(t) && !in_memory) {
        size = type_size(t);
        parts = classify(t, cls, &gp, &fp);
        if (cls[0] == C_X87) {
            parts = 0;
            c->f80 = 1;
        }
        gp = fp = 0;
        for (k = 0; k < parts; k++) {
            c->res[k] = new_vreg(part_type(size, k, cls[k]));
            c->reshard[k] = cls[k] == C_INT ? (gp++ ? RDX : RAX)
                : XMM0 + fp++;
        }
        c->nres = parts;
    } else if (!is_record(t) && t->kind != T_VOID) {
        if (t->kind == T_LDOUBLE) {
            c->f80 = 1;
        } else {
            c->nres = 1;
            c->res[0] = new_vreg(ir_type(t));
            c->reshard[0] = ir_type(t) >= F32 ? XMM0 : RAX;
        }
    }
    if (!c->f80 && can_inline(c)) {
        end = new_block();
        for (k = 0; k < c->nres; k++)
            fn->var[c->res[k]] = 1;
        jump(copy_code(c->fn->code, c, end));
        cur = end;
        v = c->nres ? c->res[0] : 0;
    } else {
        i = put(O_CALL, c->f80 ? F80 : 0, c->f80 ? new_vreg(F80) : 0, v, 0);
        i->call = c;
        for (k = 0; k < c->nres; k++)
            fn->def[c->res[k]] = i;
        v = c->f80 ? i->dst : c->nres ? c->res[0] : 0;
    }
    if (root) {
        put(O_COPY, F64, root, v, 0);
        jump(end);
        cur = end;
        return root;
    }
    if (is_record(t)) {
        if (c->f80)
            store(T_LDOUBLE, place_at(addr, 0L), v, 0);
        for (k = 0; k < parts; k++)
            store_part(addr, size, k, cls[k], c->res[k]);
        return addr;
    }
    /* a callee need not have extended a narrow result */
    if (t->kind != T_VOID && ir_type(t) == I32 && t->kind != T_INT
        && t->kind != T_UINT)
        v = narrow(v, t);
    return v;
}

static void va_start_(Node *n)
{
    int ap;

    ap = expr(n->a);
    store(T_INT, place_at(ap, 0L), iconst(I32, named_gp * 8L), 0);
    store(T_INT, place_at(ap, 4L), iconst(I32, 48 + named_fp * 16L), 0);
    store(T_LONG, place_at(ap, 8L),
          constant_value(O_ARGA, I64, NULL, 0, named_stack, 0.0L), 0);
    store(T_LONG, place_at(ap, 16L), slot_place(save_slot).base, 0);
}

/* The address of the next argument. */
static int va_arg_(Node *n)
{
    Type *t;
    Block *regs, *stack, *end;
    int cls[2], gp, fp, k, i, r, ap, off, p, to;
    Place at;

    t = n->type->base;
    ap = expr(n->a);
    k = classify(t, cls, &gp, &fp);
    stack = new_block();
    end = new_block();
    r = new_var_reg(I64);
    if (cls[0] != C_MEM && cls[0] != C_X87) {
        if (gp) {
            regs = new_block();
            off = load(T_INT, place_at(ap, 0L), 0);
            compare_branch(CC_ULE, I32, off, iconst(I32, 48 - gp * 8L),
                           regs, stack);
            cur = regs;
        }
        if (fp) {
            regs = new_block();
            off = load(T_INT, place_at(ap, 4L), 0);
            compare_branch(CC_ULE, I32, off, iconst(I32, 176 - fp * 16L),
                           regs, stack);
            cur = regs;
        }
        p = 0;
        to = n->sym ? sym_address(n->sym) : 0;
        for (i = 0; i < k; i++) {
            at = place_at(ap, cls[i] == C_INT ? 0L : 4L);
            off = load(T_INT, at, 0);
            store(T_INT, at, value(O_ADD, I32, off,
                                   iconst(I32, cls[i] == C_INT ? 8L : 16L)),
                  0);
            off = value(O_ZEXT32, I64, off, 0);
            p = load(T_LONG, place_at(ap, 16L), 0);
            p = value(O_ADD, I64, p, off);
            if (n->sym)
                store(T_LONG, place_at(to, i * 8L),
                      load(T_LONG, place_at(p, 0L), 0), 0);
        }
        put(O_COPY, I64, r, n->sym ? to : p, 0);
        jump(end);
    } else {
        jump(stack);
    }
    cur = stack;
    p = load(T_LONG, place_at(ap, 8L), 0);
    if (type_align(t) > 8)
        p = value(O_AND, I64, add_const(p, 15L), iconst(I64, -16L));
    store(T_LONG, place_at(ap, 8L),
          add_const(p, (type_size(t) + 7) / 8 * 8), 0);
    put(O_COPY, I64, r, p, 0);
    jump(end);
    cur = end;
    return r;
}

/* ---- expressions ---- */

static int assign(Node *n)
{
    Node *l;
    Type *t;
    Place p;
    int v, vol;

    l = n->a;
    t = l->type;
    vol = is_volatile(t);
    if (is_record(t) || t->kind == T_ARRAY) {
        v = expr(n->b);
        p = lvalue(l);
        p.base = place_value(p);
        copy_record(t, p.base, v, vol || is_volatile(n->b->type));
        return p.base;
    }
    v = expr(n->b);
    p = lvalue(l);
    if (l->kind == N_MEMBER && l->mem->is_bits)
        return store_bits(l->mem, t, p, v, vol);
    store(mem_type(t), p, v, vol);
    return v;
}

static int int_cc(int kind, int uns)
{
    switch (kind) {
    case N_LT: return uns ? CC_ULT : CC_LT;
    case N_LE: return uns ? CC_ULE : CC_LE;
    case N_EQ: return CC_EQ;
    }
    return CC_NE;
}

static int has_effects(Node *n)
{
    if (!n)
        return 0;
    if (!n->effects) {
        n->effects = 1;
        if (n->kind == N_CALL || n->kind == N_ASSIGN || n->kind == N_VAARG
            || n->kind == N_VASTART || has_effects(n->a)
            || has_effects(n->b) || has_effects(n->c))
            n->effects = 2;
    }
    return n->effects == 2;
}

/* Is n the remainder of a signed division by a power of two?  Whether that
 * is zero depends only on the low bits. */
static int low_bits(Node *n)
{
    int v, ty;
    long d;

    if (n->kind != N_MOD || n->b->kind != N_NUM || is_unsigned(n->a->type))
        return 0;
    d = n->b->num;
    if (d <= 0 || (d & (d - 1)))
        return 0;
    ty = ir_type(n->type);
    v = expr(n->a);
    return value(O_AND, ty, v, iconst(ty, d - 1));
}

/* Evaluate both operands of n.  The order is up to us, but code exists that
 * wants the effects of a call in one to be seen by the other. */
static void operands(Node *n, int *a, int *b)
{
    if (has_effects(n->b) && !has_effects(n->a)) {
        *b = expr(n->b);
        *a = expr(n->a);
        return;
    }
    *a = 0;
    if ((n->kind == N_EQ || n->kind == N_NE) && n->b->kind == N_NUM
        && n->b->num == 0)
        *a = low_bits(n->a);
    if (!*a)
        *a = expr(n->a);
    *b = expr(n->b);
}

static int binary(Node *n)
{
    int a, b, ty, uns, op;

    operands(n, &a, &b);
    ty = ir_type(n->a->type);
    uns = is_unsigned(n->a->type) || n->a->type->kind == T_PTR;
    if (n->kind >= N_LT && n->kind <= N_NE)
        return compare_value(int_cc(n->kind, uns && ty < F32), ty, a, b);
    if (ty >= F32) {
        op = n->kind == N_ADD ? O_FADD : n->kind == N_SUB ? O_FSUB
            : n->kind == N_MUL ? O_FMUL : O_FDIV;
        return value(op, ty, a, b);
    }
    ty = ir_type(n->type);
    switch (n->kind) {
    case N_ADD: op = O_ADD; break;
    case N_SUB: op = O_SUB; break;
    case N_MUL: op = O_MUL; break;
    case N_AND: op = O_AND; break;
    case N_OR: op = O_OR; break;
    case N_XOR: op = O_XOR; break;
    case N_DIV: op = uns ? O_UDIV : O_DIV; break;
    case N_MOD: op = uns ? O_UMOD : O_MOD; break;
    default:                          /* the count is always an I32 */
        if (fn->type[b] == I64)
            b = value(O_TRUNC, I32, b, 0);
        op = n->kind == N_SHL ? O_SHL : uns ? O_SHR : O_SAR;
    }
    return value(op, ty, a, b);
}

static int expr(Node *n)
{
    Block *t, *f, *end;
    int r, v, ty;
    Place p;

    switch (n->kind) {
    case N_NUM:
        return iconst(ir_type(n->type), n->num);
    case N_FNUM:
        return fconst(ir_type(n->type), n->fnum);
    case N_VAR:
    case N_DEREF:
    case N_MEMBER:
        p = lvalue(n);
        if (n->kind == N_MEMBER && n->mem->is_bits) {
            v = load(T_INT, p, is_volatile(n->type));
            return load_bits(n->mem, n->type, v, n->mem->bit_off);
        }
        if (!is_scalar(n->type))
            return n->type->kind == T_VOID ? 0 : place_value(p);
        return load(mem_type(n->type), p, is_volatile(n->type));
    case N_ADDR:
        return place_value(lvalue(n->a));
    case N_CAST:
        v = expr(n->a);
        return convert(v, n->a->type, n->type);
    case N_NEG:
        v = expr(n->a);
        ty = ir_type(n->type);
        return value(ty >= F32 ? O_FNEG : O_NEG, ty, v, 0);
    case N_BITNOT:
        v = expr(n->a);
        return value(O_NOT, ir_type(n->type), v, 0);
    case N_NOT:
        ty = ir_type(n->a->type);
        if (ty < F32 && n->a->kind != N_ANDAND && n->a->kind != N_OROR) {
            v = low_bits(n->a);
            if (!v)
                v = expr(n->a);
            return compare_value(CC_EQ, ty, v, iconst(ty, 0L));
        }
        /* fall through */
    case N_ANDAND:
    case N_OROR:
        r = new_var_reg(I32);
        t = new_block();
        f = new_block();
        end = new_block();
        branch(n, t, f);
        cur = t;
        put(O_COPY, I32, r, iconst(I32, 1L), 0);
        jump(end);
        cur = f;
        put(O_COPY, I32, r, iconst(I32, 0L), 0);
        jump(end);
        cur = end;
        return r;
    case N_COND:
        t = new_block();
        f = new_block();
        end = new_block();
        r = n->type->kind == T_VOID ? 0 : new_var_reg(ir_type(n->type));
        branch(n->a, t, f);
        cur = t;
        v = expr(n->b);
        if (r)
            put(O_COPY, fn->type[r], r, v, 0);
        jump(end);
        cur = f;
        v = expr(n->c);
        if (r)
            put(O_COPY, fn->type[r], r, v, 0);
        jump(end);
        cur = end;
        return r;
    case N_COMMA:
        expr(n->a);
        return expr(n->b);
    case N_ASSIGN:
        return assign(n);
    case N_CALL:
        return call(n);
    case N_VASTART:
        va_start_(n);
        return 0;
    case N_VAARG:
        return va_arg_(n);
    }
    return binary(n);
}

static void branch(Node *n, Block *t, Block *f)
{
    Block *mid;
    int a, b, ty, uns;

    switch (n->kind) {
    case N_NUM:
        jump(n->num ? t : f);
        return;
    case N_NOT:
        branch(n->a, f, t);
        return;
    case N_ANDAND:
        mid = new_block();
        branch(n->a, mid, f);
        cur = mid;
        branch(n->b, t, f);
        return;
    case N_OROR:
        mid = new_block();
        branch(n->a, t, mid);
        cur = mid;
        branch(n->b, t, f);
        return;
    case N_LT:
    case N_LE:
    case N_EQ:
    case N_NE:
        operands(n, &a, &b);
        ty = ir_type(n->a->type);
        uns = ty < F32 && (is_unsigned(n->a->type)
                           || n->a->type->kind == T_PTR);
        compare_branch(int_cc(n->kind, uns), ty, a, b, t, f);
        return;
    }
    a = low_bits(n);
    if (!a)
        a = expr(n);
    ty = ir_type(n->type);
    compare_branch(CC_NE, ty, a, ty >= F32 ? fconst(ty, 0.0L)
                   : iconst(ty, 0L), t, f);
}

/* ---- statements ---- */

static Block *label_block(int label)
{
    struct Target *t;

    for (t = targets[label & 255]; t; t = t->next)
        if (t->label == label)
            return t->block;
    t = ir_alloc(sizeof *t);
    t->label = label;
    t->block = new_block();
    t->next = targets[label & 255];
    targets[label & 255] = t;
    return t->block;
}

static int by_value(const void *a, const void *b)
{
    const Case *p, *q;

    p = *(const Case *const *)a;
    q = *(const Case *const *)b;
    return p->value < q->value ? -1 : p->value > q->value;
}

/* Choose among n sorted cases: a few comparisons, a table, or a split. */
static void choose(int v, int ty, Case **c, int n, Block *other)
{
    Block *b, *lo, *hi;
    Ins *i;
    unsigned long range, k;
    int j;

    if (n <= 4) {
        for (j = 0; j < n; j++) {
            b = new_block();
            compare_branch(CC_EQ, ty, v, iconst(ty, c[j]->value),
                           label_block(c[j]->label), b);
            cur = b;
        }
        jump(other);
        return;
    }
    range = (unsigned long)c[n - 1]->value - (unsigned long)c[0]->value;
    if (range / 3 <= (unsigned long)n) {
        if (c[0]->value)
            v = value(O_SUB, ty, v, iconst(ty, c[0]->value));
        b = new_block();
        compare_branch(CC_ULE, ty, v, iconst(ty, (long)range), b, other);
        cur = b;
        if (ty == I32)
            v = value(O_ZEXT32, I64, v, 0);
        i = put(O_JTAB, I64, 0, v, 0);
        i->ntargets = (int)range + 1;
        i->targets = ir_alloc((size_t)i->ntargets * sizeof *i->targets);
        for (k = 0, j = 0; k <= range; k++)
            if ((unsigned long)c[j]->value - (unsigned long)c[0]->value == k)
                i->targets[k] = label_block(c[j++]->label);
            else
                i->targets[k] = other;
        return;
    }
    lo = new_block();
    hi = new_block();
    compare_branch(CC_LT, ty, v, iconst(ty, c[n / 2]->value), lo, hi);
    cur = lo;
    choose(v, ty, c, n / 2, other);
    cur = hi;
    choose(v, ty, c + n / 2, n - n / 2, other);
}

static void switch_(Node *n)
{
    Case *c, **v;
    int count, ty, x;

    x = expr(n->a);
    ty = ir_type(n->a->type);
    count = 0;
    for (c = n->cases; c; c = c->next)
        count++;
    v = ir_alloc((size_t)(count + 1) * sizeof *v);
    count = 0;
    for (c = n->cases; c; c = c->next) {
        if (ty == I32)
            c->value = (long)(int)c->value;
        v[count++] = c;
    }
    qsort(v, (size_t)count, sizeof *v, by_value);
    choose(x, ty, v, count, label_block(n->label ? n->label : n->brk));
    cur = new_block();
}

static void return_(Node *n)
{
    int v, cls[2], gp, fp, parts, k;
    Type *t;
    Call *c;
    Ins *i;

    v = n->a ? expr(n->a) : 0;
    c = ir_alloc(sizeof *c);
    c->arg = ir_alloc(2 * sizeof *c->arg);
    c->hard = ir_alloc(2 * sizeof *c->hard);
    if (v && n->a->type->kind != T_VOID) {
        t = n->a->type;
        if (is_record(t)) {
            parts = classify(t, cls, &gp, &fp);
            if (cls[0] == C_MEM) {
                k = load(T_LONG, slot_place(hidden), 0);
                put(O_MEMCPY, 0, 0, k, v)->imm = type_size(t);
                c->arg[0] = k;
                c->hard[0] = RAX;
                c->nargs = 1;
            } else if (cls[0] == C_X87) {
                v = load(T_LDOUBLE, place_at(v, 0L), 0);
                c->f80 = 1;
            } else {
                v = loadable(t, v);
                gp = fp = 0;
                for (k = 0; k < parts; k++) {
                    c->arg[k] = load_part(v, type_size(t), k, cls[k]);
                    c->hard[k] = cls[k] == C_INT ? (gp++ ? RDX : RAX)
                        : XMM0 + fp++;
                }
                c->nargs = parts;
            }
        } else if (t->kind == T_LDOUBLE) {
            c->f80 = 1;
        } else {
            c->arg[0] = v;
            c->hard[0] = ir_type(t) >= F32 ? XMM0 : RAX;
            c->nargs = 1;
        }
    }
    i = put(O_RET, c->f80 ? F80 : 0, 0, c->f80 ? v : 0, 0);
    i->call = c;
    cur = new_block();
}

static void statement(Node *n)
{
    Block *t, *f, *end;

    switch (n->kind) {
    case N_EXPR:
        expr(n->a);
        break;
    case N_BLOCK:
        for (n = n->a; n; n = n->next)
            statement(n);
        break;
    case N_IF:
        t = new_block();
        f = new_block();
        branch(n->a, t, f);
        cur = t;
        statement(n->b);
        if (n->c) {
            end = new_block();
            jump(end);
            cur = f;
            statement(n->c);
            f = end;
        }
        enter_block(f);
        break;
    case N_LOOP:
        /* the test is duplicated in front of the loop */
        t = new_block();
        end = label_block(n->brk);
        if (!n->post && n->a)
            branch(n->a, t, end);
        else
            jump(t);
        cur = t;
        statement(n->c);
        enter_block(label_block(n->cont));
        if (n->b)
            expr(n->b);
        if (n->a)
            branch(n->a, t, end);
        else
            jump(t);
        cur = end;
        break;
    case N_SWITCH:
        switch_(n);
        statement(n->b);
        enter_block(label_block(n->brk));
        break;
    case N_LABEL:
        enter_block(label_block(n->label));
        break;
    case N_JUMP:
        jump(label_block(n->label));
        cur = new_block();
        break;
    case N_RETURN:
        return_(n);
        break;
    }
}

/* ---- functions ---- */

static void parameters(Func *f)
{
    ArgState st;
    ArgLoc *locs;
    Param *p;
    Sym *s;
    Type *t;
    Ins *in;
    int i, j, gp, fp, *regs, v, ty, n, from_double;
    long size;

    n = f->nparams;
    locs = ir_alloc((size_t)(n + 1) * sizeof *locs);
    regs = ir_alloc((size_t)(2 * n + 1) * sizeof *regs);
    st.gp = returns_in_memory(f->sym->type->base);
    st.fp = 0;
    st.stack = 0;
    v = 0;
    if (st.gp) {
        v = new_vreg(I64);
        put(O_PARAM, I64, v, 0, 0)->imm = RDI;
    }
    /* first take everything out of the registers */
    for (p = f->params, i = 0; p; p = p->next, i++) {
        from_double = p->type->kind == T_FLOAT && f->sym->type->oldstyle;
        t = from_double ? ty_double : p->type;
        gp = st.gp;
        fp = st.fp;
        locate(t, &st, &locs[i]);
        size = type_size(t);
        for (j = 0; j < locs[i].n; j++) {
            ty = is_record(t) ? part_type(size, j, locs[i].cls[j])
                : ir_type(t);
            regs[2 * i + j] = new_vreg(ty);
            in = put(O_PARAM, ty, regs[2 * i + j], 0, 0);
            in->imm = locs[i].cls[j] == C_INT ? hard_gp(gp++) : XMM0 + fp++;
        }
    }
    if (st.gp && v) {
        hidden = new_slot(8L, 8);
        store(T_LONG, slot_place(hidden), v, 0);
    }
    for (p = f->params, i = 0; p; p = p->next, i++) {
        s = f->param_syms[i];
        t = p->type;
        from_double = t->kind == T_FLOAT && f->sym->type->oldstyle;
        if (!locs[i].n) {
            fn->no_inline = 1;
            v = constant_value(O_ARGA, I64, NULL, 0, locs[i].off, 0.0L);
            if (is_record(t)) {
                s->vreg = v;
                continue;
            }
            v = from_double ? value(O_F2F, F32, load(T_DOUBLE,
                                                     place_at(v, 0L), 0), 0)
                : load(mem_type(t), place_at(v, 0L), 0);
        } else if (is_record(t)) {
            for (j = 0; j < locs[i].n; j++)
                store_part(sym_address(s), type_size(t), j, locs[i].cls[j],
                           regs[2 * i + j]);
            continue;
        } else {
            v = regs[2 * i];
            if (from_double)
                v = value(O_F2F, F32, v, 0);
            else if (ir_type(t) == I32 && t->kind != T_INT
                     && t->kind != T_UINT)
                v = narrow(v, t);
        }
        store(mem_type(t), place_at(sym_address(s), 0L), v, 0);
    }
    named_gp = st.gp;
    named_fp = st.fp;
    named_stack = st.stack;
}

/* setjmp returns more than once, which breaks the optimizer's view of what
 * registers hold; such functions keep everything in memory instead. */
static int calls_setjmp(const Node *n)
{
    for (; n; n = n->next) {
        if (n->kind == N_VAR && n->sym && n->sym->kind == S_FUNC
            && (strcmp(n->sym->label, "_setjmp") == 0
                || strcmp(n->sym->label, "setjmp") == 0))
            return 1;
        if (calls_setjmp(n->a) || calls_setjmp(n->b) || calls_setjmp(n->c))
            return 1;
    }
    return 0;
}

int compile_function(Func *f)
{
    Call *c;
    Ins *i;
    int ok;

    if (calls_setjmp(f->body))
        return 0;
    fn = new_fn(f);
    memset(targets, 0, sizeof targets);
    new_vreg(I32);                    /* so that the tables exist */
    fn->entry = cur = new_block();
    if (f->sym->type->variadic) {
        save_slot = new_slot(176L, 16);
        put(O_VASAVE, 0, 0, slot_place(save_slot).base, 0);
    }
    parameters(f);
    enter_block(new_block());
    statement(f->body);
    c = ir_alloc(sizeof *c);
    if (strcmp(f->sym->label, "main") == 0) {
        c->arg = ir_alloc(sizeof *c->arg);
        c->hard = ir_alloc(sizeof *c->hard);
        c->arg[0] = iconst(I32, 0L);
        c->hard[0] = RAX;
        c->nargs = 1;
    }
    i = put(O_RET, 0, 0, 0, 0);
    i->call = c;
    /* the analyses need memory in proportion to this product */
    ok = (double)fn->nblocks * fn->nvregs < 2e8;
    if (ok) {
        optimize();
        keep_for_inlining();
        ok = generate();
    }
    free_fn(fn);
    fn = NULL;
    return ok;
}
