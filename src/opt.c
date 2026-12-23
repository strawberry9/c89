/* opt.c - improve a function in its intermediate representation.
 *
 * Slots whose address goes nowhere become virtual registers, the function is
 * put in SSA form, and then: value numbering with folding, algebraic
 * simplification and forwarding of stored values; removal of dead code;
 * cleaning up of branches; moving invariant code out of loops. */
#include <stdlib.h>
#include <string.h>
#include "ir.h"

#define BITS 64
#define HAS(set, n) ((set)[(n) / BITS] >> (n) % BITS & 1)
#define ADD(set, n) ((set)[(n) / BITS] |= 1UL << (n) % BITS)

/* What is known to be in memory.  A place is an object and an offset, or a
 * pointer and an offset from it. */
typedef struct MemVal {
    int base;
    long disp;
    int mt;
    int val;
} MemVal;

enum { MAX_MEM = 48, MAX_PARTS = 24 };

static int changed;
static int *copy_of;          /* what a removed value was replaced with */
static int ncopy;             /* later values are never replaced */
static char *escapes;         /* slots whose address may be anywhere */

/* ---- order, dominators, loops ---- */

static int successors(const Block *b, Block **s, int k)
{
    const Ins *i;

    i = b->last;
    *s = NULL;
    if (!i)
        return 0;
    if (i->op == O_JTAB) {
        if (k >= i->ntargets)
            return 0;
        *s = i->targets[k];
        return 1;
    }
    if (k == 0)
        *s = i->t;
    else if (k == 1)
        *s = i->f;
    return *s != NULL;
}

static int is_pred(const Block *b, const Block *p)
{
    int i;

    for (i = 0; i < b->npred; i++)
        if (b->pred[i] == p)
            return 1;
    return 0;
}

typedef struct Visit {
    Block *b, *s[2];
    int k, n;
} Visit;

/* Number the blocks in reverse postorder, dropping unreachable ones, and
 * find predecessors.  Of two successors the one in the deeper loop comes
 * first in the result, so that loops stay in one piece. */
void find_order(void)
{
    Visit *stack, *v;
    Block **order, *b, *s;
    Ins *i;
    int n, sp, k, j, total;

    total = fn->nblocks;
    stack = ir_alloc((size_t)(total + 1) * sizeof *stack);
    order = ir_alloc((size_t)(total + 1) * sizeof *order);
    for (k = 0; k < total; k++) {
        b = fn->block[k];
        b->reached = 0;
        b->npred = 0;
        /* nothing after a jump */
        for (i = b->first; i; i = i->next)
            if (i->op >= O_JMP && i->op <= O_RET) {
                i->next = NULL;
                b->last = i;
            }
    }
    n = 0;
    sp = 0;
    stack[sp++].b = fn->entry;
    fn->entry->reached = 1;
    stack[0].k = -1;
    while (sp > 0) {
        v = &stack[sp - 1];
        b = v->b;
        if (v->k < 0) {
            v->k = 0;
            v->n = 0;
            if (b->last->op != O_JTAB) {
                while (v->n < 2 && successors(b, &s, v->n))
                    v->s[v->n++] = s;
                /* visited first means placed last */
                if (v->n == 2 && v->s[1]->depth <= v->s[0]->depth) {
                    s = v->s[0];
                    v->s[0] = v->s[1];
                    v->s[1] = s;
                }
            } else {
                v->n = b->last->ntargets;
            }
        }
        if (v->k >= v->n) {
            order[n++] = b;
            sp--;
            continue;
        }
        s = b->last->op == O_JTAB ? b->last->targets[v->n - 1 - v->k]
            : v->s[v->k];
        v->k++;
        if (!s->reached) {
            s->reached = 1;
            stack[sp].b = s;
            stack[sp++].k = -1;
        }
    }
    fn->nblocks = n;
    for (k = 0; k < n; k++) {
        fn->block[k] = order[n - 1 - k];
        fn->block[k]->id = k;
    }
    for (j = 0; j < 2; j++)
        for (k = 0; k < n; k++) {
            b = fn->block[k];
            for (sp = 0; successors(b, &s, sp); sp++) {
                if (j == 0) {
                    s->reached++;     /* an upper limit */
                    continue;
                }
                if (s->npred == 0)
                    s->pred = ir_alloc((size_t)s->reached
                                       * sizeof *s->pred);
                if (!is_pred(s, b))
                    s->pred[s->npred++] = b;
            }
        }
    /* forget values from edges that are gone */
    for (k = 0; k < n; k++) {
        b = fn->block[k];
        for (i = b->first; i && i->op == O_PHI; i = i->next) {
            for (j = sp = 0; j < i->nargs; j++)
                if (is_pred(b, i->from[j])) {
                    i->args[sp] = i->args[j];
                    i->from[sp++] = i->from[j];
                }
            i->nargs = sp;
        }
    }
}

static Block *common_dom(Block *a, Block *b)
{
    while (a != b) {
        while (a->id > b->id)
            a = a->idom;
        while (b->id > a->id)
            b = b->idom;
    }
    return a;
}

static void find_dominators(void)
{
    Block *b, *d, **path;
    int k, j, again, n, clock;

    for (k = 0; k < fn->nblocks; k++) {
        fn->block[k]->idom = NULL;
        fn->block[k]->kid = NULL;
    }
    fn->entry->idom = fn->entry;
    do {
        again = 0;
        for (k = 1; k < fn->nblocks; k++) {
            b = fn->block[k];
            d = NULL;
            for (j = 0; j < b->npred; j++)
                if (b->pred[j]->idom)
                    d = d ? common_dom(d, b->pred[j]) : b->pred[j];
            if (d != b->idom) {
                b->idom = d;
                again = 1;
            }
        }
    } while (again);
    for (k = fn->nblocks - 1; k > 0; k--) {
        b = fn->block[k];
        b->sibling = b->idom->kid;
        b->idom->kid = b;
    }
    /* number the tree so that dominance is an interval test */
    path = ir_alloc((size_t)(fn->nblocks + 1) * sizeof *path);
    n = clock = 0;
    path[n++] = fn->entry;
    fn->entry->pre = clock++;
    fn->entry->sibling = NULL;
    d = fn->entry->kid;
    while (n > 0) {
        if (d) {
            d->pre = clock++;
            path[n++] = d;
            d = d->kid;
        } else {
            b = path[--n];
            b->post = clock++;
            d = b->sibling;
        }
    }
}

static int dominates(const Block *a, const Block *b)
{
    return a->pre <= b->pre && b->post <= a->post;
}

/* The blocks of the loop with the given header; all of them get mark. */
static int loop_blocks(Block *head, Block **list, int *mark, int id)
{
    int n, k, j;

    n = 0;
    list[n++] = head;
    mark[head->id] = id;
    for (j = 0; j < head->npred; j++)
        if (dominates(head, head->pred[j])
            && mark[head->pred[j]->id] != id) {
            mark[head->pred[j]->id] = id;
            list[n++] = head->pred[j];
        }
    for (k = 1; k < n; k++)
        for (j = 0; j < list[k]->npred; j++)
            if (mark[list[k]->pred[j]->id] != id) {
                mark[list[k]->pred[j]->id] = id;
                list[n++] = list[k]->pred[j];
            }
    return n;
}

static int is_loop(const Block *b)
{
    int j;

    for (j = 0; j < b->npred; j++)
        if (dominates(b, b->pred[j]))
            return 1;
    return 0;
}

void find_loops(void)
{
    Block **list;
    int *mark, k, j, n;

    find_dominators();
    list = ir_alloc((size_t)(fn->nblocks + 1) * sizeof *list);
    mark = ir_alloc((size_t)(fn->nblocks + 1) * sizeof *mark);
    for (k = 0; k < fn->nblocks; k++)
        fn->block[k]->depth = 0;
    for (k = 0; k < fn->nblocks; k++)
        if (is_loop(fn->block[k])) {
            n = loop_blocks(fn->block[k], list, mark, k + 1);
            for (j = 0; j < n; j++)
                list[j]->depth++;
        }
}

/* ---- slots to registers ---- */

typedef struct Part {
    long disp;
    int mt, var;
} Part;

typedef struct SlotInfo {
    int bad, n;
    Part part[MAX_PARTS];
} SlotInfo;

static Ins *slot_of(int v)
{
    Ins *d;

    d = v ? fn->def[v] : NULL;
    return d && d->op == O_SLOT ? d : NULL;
}

/* Can accesses of these types to the same place share a variable?  A double
 * and its bits as an integer can: that is what a union is often used for. */
static int may_share(int m, int n)
{
    return m == n || (m == T_LONG && n == T_DOUBLE)
        || (m == T_DOUBLE && n == T_LONG);
}

static void note_access(SlotInfo *s, long disp, int mt)
{
    int k;
    Part *p;

    for (k = 0; k < s->n; k++) {
        p = &s->part[k];
        if (p->disp == disp && may_share(p->mt, mt))
            return;
        if (disp < p->disp + mem_size(p->mt)
            && p->disp < disp + mem_size(mt)) {
            s->bad = 1;               /* overlaps in another way */
            return;
        }
    }
    if (s->n == MAX_PARTS) {
        s->bad = 1;
        return;
    }
    s->part[s->n].disp = disp;
    s->part[s->n].mt = mt;
    s->part[s->n++].var = 0;
}

static int part_var(SlotInfo *s, long disp, int mt, int ty)
{
    int k;

    for (k = 0; s->part[k].disp != disp || !may_share(s->part[k].mt, mt); k++)
        ;
    if (!s->part[k].var) {
        s->part[k].var = new_vreg(ty);
        fn->var[s->part[k].var] = 1;
    }
    return s->part[k].var;
}

/* Replace slots by variables where every access is a plain load or store of
 * a separate part.  Returns whether there were any. */
static int promote_slots(void)
{
    SlotInfo **info, *s;
    Ins *i, *d;
    int k, j, *u, found;

    if (fn->nslots == 1)
        return 0;
    info = ir_alloc((size_t)fn->nslots * sizeof *info);
    for (k = 0; k < fn->nblocks; k++)
        for (i = fn->block[k]->first; i; i = i->next)
            for (j = 0; (u = use_of(i, j)) != NULL; j++) {
                d = slot_of(*u);
                if (!d)
                    continue;
                if (!info[d->slot])
                    info[d->slot] = ir_alloc(sizeof **info);
                s = info[d->slot];
                if (j == 0 && (i->op == O_LOAD || i->op == O_STORE)
                    && !i->vol)
                    note_access(s, d->imm + i->disp, i->mt);
                else
                    s->bad = 1;
            }
    found = 0;
    for (k = 0; k < fn->nblocks; k++)
        for (i = fn->block[k]->first; i; i = i->next) {
            if (i->op != O_LOAD && i->op != O_STORE)
                continue;
            d = slot_of(i->a);
            if (!d || info[d->slot]->bad)
                continue;
            found = 1;
            j = part_var(info[d->slot], d->imm + i->disp, i->mt, i->ty);
            if (i->op == O_LOAD) {
                i->a = j;
            } else {
                i->a = i->b;
                i->b = 0;
                i->dst = j;
            }
            i->op = i->ty == fn->type[j] ? O_COPY : O_BITS;
            if (i->dst == j)
                i->ty = fn->type[j];
        }
    return found;
}

/* ---- SSA form ---- */

typedef struct Undo {
    int var, old;
} Undo;

static int *var_index;        /* 1.. for variables */
static int *current;          /* the value a variable has now */
static Undo *undo;
static int nundo, undo_cap;

static void set_current(int var, int v)
{
    Undo *u;

    if (nundo == undo_cap) {
        undo_cap = undo_cap ? undo_cap * 2 : 256;
        u = ir_alloc((size_t)undo_cap * sizeof *u);
        if (nundo)
            memcpy(u, undo, (size_t)nundo * sizeof *u);
        undo = u;
    }
    undo[nundo].var = var;
    undo[nundo++].old = current[var];
    current[var] = v;
}

static int current_value(int var)
{
    int ty;

    if (current[var])
        return current[var];
    ty = fn->type[var];               /* used before it is set */
    return ty >= F32 ? fconst(ty, 0.0L) : iconst(ty, 0L);
}

static void rename_block(Block *b)
{
    Ins *i;
    Block *s;
    int k, j, *u, v;

    for (i = b->first; i; i = i->next) {
        if (i->op != O_PHI)
            for (k = 0; (u = use_of(i, k)) != NULL; k++)
                if (*u >= NHARD && fn->var[*u])
                    *u = current_value(*u);
        if (i->dst && fn->var[i->dst]) {
            v = new_vreg(fn->type[i->dst]);
            fn->def[v] = i;
            set_current(i->dst, v);
            i->dst = v;
        }
    }
    for (k = 0; successors(b, &s, k); k++)
        for (i = s->first; i && i->op == O_PHI; i = i->next)
            for (j = 0; j < i->nargs; j++)
                if (i->from[j] == b && i->args[j]
                    && fn->var[i->args[j]])
                    i->args[j] = current_value(i->args[j]);
}

static void find_frontiers(void)
{
    Block *b, *r;
    int k, j, pass;

    for (k = 0; k < fn->nblocks; k++)
        fn->block[k]->nfront = 0;
    for (pass = 0; pass < 2; pass++) {
        for (k = 0; k < fn->nblocks; k++) {
            b = fn->block[k];
            if (b->npred < 2)
                continue;
            for (j = 0; j < b->npred; j++)
                for (r = b->pred[j]; r != b->idom; r = r->idom) {
                    if (pass == 0) {
                        r->nfront++;  /* an upper limit */
                        continue;
                    }
                    if (!r->nfront || r->front[r->nfront - 1] != b)
                        r->front[r->nfront++] = b;
                }
        }
        for (k = 0; k < fn->nblocks && pass == 0; k++) {
            b = fn->block[k];
            b->front = ir_alloc((size_t)(b->nfront + 1) * sizeof *b->front);
            b->nfront = 0;
        }
    }
}

static void add_phi(Block *b, int var)
{
    Ins *i;
    int k;

    i = new_ins(O_PHI, fn->type[var], var, 0, 0);
    i->nargs = b->npred;
    i->args = ir_alloc((size_t)b->npred * sizeof *i->args);
    i->from = ir_alloc((size_t)b->npred * sizeof *i->from);
    for (k = 0; k < b->npred; k++) {
        i->args[k] = var;
        i->from[k] = b->pred[k];
    }
    if (b->first)
        insert_before(b->first, i);
    else
        append(b, i);
}

static void variable_liveness(int n)
{
    size_t words, w;
    Block *b, *s;
    Ins *i;
    unsigned long x;
    int k, j, *u, again;

    words = (size_t)n / BITS + 1;
    for (k = 0; k < fn->nblocks; k++) {
        b = fn->block[k];
        b->in = ir_alloc(4 * words * sizeof *b->in);
        b->out = b->in + words;
        b->use = b->out + words;
        b->def = b->use + words;
        for (i = b->first; i; i = i->next) {
            if (i->op != O_PHI)
                for (j = 0; (u = use_of(i, j)) != NULL; j++)
                    if (*u >= NHARD && var_index[*u]
                        && !HAS(b->def, var_index[*u]))
                        ADD(b->use, var_index[*u]);
            if (i->dst && var_index[i->dst])
                ADD(b->def, var_index[i->dst]);
        }
    }
    do {
        again = 0;
        for (k = fn->nblocks - 1; k >= 0; k--) {
            b = fn->block[k];
            for (j = 0; successors(b, &s, j); j++)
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

static void build_ssa(void)
{
    int nvars, v, k, n, j, *vars, *has, *next_def, *head, ndefs, total;
    Block **work, *b, **def_block, **path;
    Ins *i;
    int *marks, np;

    nvars = 0;
    total = fn->nvregs;
    var_index = ir_alloc((size_t)total * sizeof *var_index);
    vars = ir_alloc((size_t)(total + 1) * sizeof *vars);
    for (v = NHARD; v < total; v++)
        if (fn->var[v]) {
            var_index[v] = ++nvars;
            vars[nvars] = v;
        }
    if (nvars == 0)
        return;
    variable_liveness(nvars);
    find_frontiers();

    /* where each variable is assigned */
    ndefs = 0;
    for (k = 0; k < fn->nblocks; k++)
        for (i = fn->block[k]->first; i; i = i->next)
            ndefs += (i->dst && var_index[i->dst] != 0)
                + (i->call != NULL);
    next_def = ir_alloc((size_t)(ndefs + 1) * sizeof *next_def);
    def_block = ir_alloc((size_t)(ndefs + 1) * sizeof *def_block);
    head = ir_alloc((size_t)(nvars + 1) * sizeof *head);
    ndefs = 0;
    for (k = 0; k < fn->nblocks; k++)
        for (i = fn->block[k]->first; i; i = i->next)
            if (i->dst && var_index[i->dst]) {
                v = var_index[i->dst];
                def_block[++ndefs] = fn->block[k];
                next_def[ndefs] = head[v];
                head[v] = ndefs;
            }

    work = ir_alloc((size_t)(2 * fn->nblocks + 1) * sizeof *work);
    has = ir_alloc((size_t)(fn->nblocks + 1) * sizeof *has);
    marks = ir_alloc((size_t)(fn->nblocks + 1) * sizeof *marks);
    for (v = 1; v <= nvars; v++) {
        n = 0;
        for (j = head[v]; j; j = next_def[j])
            if (marks[def_block[j]->id] != v) {
                marks[def_block[j]->id] = v;
                work[n++] = def_block[j];
            }
        while (n > 0) {
            b = work[--n];
            for (j = 0; j < b->nfront; j++) {
                k = b->front[j]->id;
                if (has[k] == v || !HAS(b->front[j]->in, v))
                    continue;
                has[k] = v;
                add_phi(b->front[j], vars[v]);
                if (marks[k] != v) {
                    marks[k] = v;
                    work[n++] = b->front[j];
                }
            }
        }
    }

    /* walk the dominator tree */
    current = ir_alloc((size_t)total * sizeof *current);
    undo = NULL;
    nundo = undo_cap = 0;
    path = ir_alloc((size_t)(fn->nblocks + 1) * sizeof *path);
    np = 0;
    b = fn->entry;
    for (;;) {
        if (b) {
            path[np] = b;
            marks[np++] = nundo;
            rename_block(b);
            b = b->kid;
        } else {
            if (np == 0)
                break;
            b = path[--np];
            while (nundo > marks[np]) {
                nundo--;
                current[undo[nundo].var] = undo[nundo].old;
            }
            b = b->sibling;
        }
    }
}

/* ---- simplification ---- */

int swap_cc(int cc)
{
    static const int t[] = {
        CC_EQ, CC_NE, CC_GT, CC_LE, CC_GE, CC_LT, CC_UGT, CC_ULE, CC_UGE,
        CC_ULT
    };

    return t[cc];
}

int invert_cc(int cc)
{
    return cc ^ 1;
}

static int final_value(int v)
{
    while (v < ncopy && copy_of[v])
        v = copy_of[v];
    return v;
}

static int is_const(int v, long *c)
{
    Ins *d;

    d = fn->def[v];
    if (!d || d->op != O_ICONST)
        return 0;
    *c = d->imm;
    return 1;
}

static int add_ins(Ins *at, int op, int ty, int a, int b)
{
    int d;

    d = new_vreg(ty);
    insert_before(at, new_ins(op, ty, d, a, b));
    return d;
}

static int compare_ints(int cc, int ty, long a, long b)
{
    unsigned long x, y;

    x = (unsigned long)a;
    y = (unsigned long)b;
    if (ty == I32) {
        x &= 0xffffffffUL;
        y &= 0xffffffffUL;
    }
    switch (cc) {
    case CC_EQ: return a == b;
    case CC_NE: return a != b;
    case CC_LT: return a < b;
    case CC_GE: return a >= b;
    case CC_LE: return a <= b;
    case CC_GT: return a > b;
    case CC_ULT: return x < y;
    case CC_UGE: return x >= y;
    case CC_ULE: return x <= y;
    }
    return x > y;
}

static int log2_of(unsigned long v)
{
    int i;

    if (v == 0 || (v & (v - 1)))
        return -1;
    for (i = 0; v > 1; v >>= 1)
        i++;
    return i;
}

/* Fold a op b.  Returns 0 if that must be left to run time. */
static int fold(int op, int ty, long a, long b, long *r)
{
    unsigned long x, y, z;
    int bits;

    bits = ty == I32 ? 32 : 64;
    x = (unsigned long)a;
    y = (unsigned long)b;
    if (ty == I32) {
        x &= 0xffffffffUL;
        y &= 0xffffffffUL;
    }
    switch (op) {
    case O_ADD: z = x + y; break;
    case O_SUB: z = x - y; break;
    case O_MUL: z = x * y; break;
    case O_AND: z = x & y; break;
    case O_OR: z = x | y; break;
    case O_XOR: z = x ^ y; break;
    case O_SHL: z = x << (y & (unsigned long)(bits - 1)); break;
    case O_SHR: z = x >> (y & (unsigned long)(bits - 1)); break;
    case O_SAR:
        y &= (unsigned long)(bits - 1);
        z = a < 0 ? ~(~(unsigned long)a >> y) : (unsigned long)a >> y;
        break;
    case O_UDIV:
    case O_UMOD:
        if (y == 0)
            return 0;
        z = op == O_UDIV ? x / y : x % y;
        break;
    case O_DIV:
    case O_MOD:
        if (b == 0 || b == -1)
            return 0;
        z = (unsigned long)(op == O_DIV ? a / b : a % b);
        break;
    default:
        return 0;
    }
    *r = ty == I32 ? (long)(int)(unsigned)(z & 0xffffffffUL) : (long)z;
    return 1;
}

static int is_commutative(int op)
{
    return op == O_ADD || op == O_MUL || op == O_AND || op == O_OR
        || op == O_XOR || op == O_FADD || op == O_FMUL || op == O_MULHS
        || op == O_MULHU;
}

/* 2^64 * hi / d, for hi < d */
static unsigned long divide_high(unsigned long hi, unsigned long d)
{
    unsigned long q;
    int k, carry;

    q = 0;
    for (k = 0; k < 64; k++) {
        carry = (int)(hi >> 63);
        hi <<= 1;
        q <<= 1;
        if (carry || hi >= d) {
            hi -= d;
            q |= 1;
        }
    }
    return q;
}

/* Divide by a constant that is not a power of two, multiplying by its
 * inverse (Granlund and Montgomery, 1994). */
static int divide_unsigned(Ins *i, int n, unsigned long d)
{
    int l, w, q, t;
    unsigned long m;

    for (l = 0; l < 64 && 1UL << l < d; l++)
        ;
    if (i->ty == I32) {
        w = add_ins(i, O_ZEXT32, I64, n, 0);
        for (t = 0; t <= l; t++) {
            /* does a multiplier of 32 bits do? */
            m = (1UL << (32 + (t < 31 ? t : 31))) / d + 1;
            if (t < 31 && m >> 32 == 0
                && m * d - (1UL << (32 + t)) <= 1UL << t) {
                q = add_ins(i, O_MUL, I64, w, iconst(I64, (long)m));
                q = add_ins(i, O_SHR, I64, q, iconst(I32, 32L + t));
                return add_ins(i, O_TRUNC, I32, q, 0);
            }
        }
        m = (((1UL << l) - d) << 32) / d + 1;
        q = add_ins(i, O_MUL, I64, w, iconst(I64, (long)m));
        q = add_ins(i, O_SHR, I64, q, iconst(I32, 32L));
        t = add_ins(i, O_SUB, I64, w, q);
        t = add_ins(i, O_SHR, I64, t, iconst(I32, 1L));
        q = add_ins(i, O_ADD, I64, q, t);
        q = add_ins(i, O_SHR, I64, q, iconst(I32, l - 1L));
        return add_ins(i, O_TRUNC, I32, q, 0);
    }
    m = divide_high((l == 64 ? 0UL : 1UL << l) - d, d) + 1;
    q = add_ins(i, O_MULHU, I64, n, iconst(I64, (long)m));
    t = add_ins(i, O_SUB, I64, n, q);
    t = add_ins(i, O_SHR, I64, t, iconst(I32, 1L));
    q = add_ins(i, O_ADD, I64, q, t);
    return add_ins(i, O_SHR, I64, q, iconst(I32, l - 1L));
}

static int divide_signed(Ins *i, int n, long d)
{
    unsigned long a, m;
    int l, q, s, ty;

    ty = i->ty;
    a = d < 0 ? -(unsigned long)d : (unsigned long)d;
    l = log2_of(a);
    if (l > 0) {                      /* round toward zero */
        s = add_ins(i, O_SAR, ty, n, iconst(I32, ty == I32 ? 31L : 63L));
        s = add_ins(i, O_SHR, ty, s, iconst(I32, (ty == I32 ? 32L : 64L)
                                            - l));
        q = add_ins(i, O_ADD, ty, n, s);
        q = add_ins(i, O_SAR, ty, q, iconst(I32, (long)l));
    } else {
        for (l = 0; 1UL << l < a; l++)
            ;
        if (ty == I32) {
            m = (1UL << (31 + l)) / a + 1;
            s = add_ins(i, O_SEXT32, I64, n, 0);
            q = add_ins(i, O_MUL, I64, s, iconst(I64, (long)m));
            q = add_ins(i, O_SAR, I64, q, iconst(I32, 31L + l));
            s = add_ins(i, O_SAR, I64, s, iconst(I32, 63L));
            q = add_ins(i, O_SUB, I64, q, s);
            q = add_ins(i, O_TRUNC, I32, q, 0);
        } else {
            m = divide_high(1UL << (l - 1), a) + 1;
            q = add_ins(i, O_MULHS, I64, n, iconst(I64, (long)m));
            q = add_ins(i, O_ADD, I64, q, n);
            q = add_ins(i, O_SAR, I64, q, iconst(I32, l - 1L));
            s = add_ins(i, O_SAR, I64, n, iconst(I32, 63L));
            q = add_ins(i, O_SUB, I64, q, s);
        }
    }
    return d < 0 ? add_ins(i, O_NEG, ty, q, 0) : q;
}

/* a op c for a constant c; returns a value for it, or 0. */
static int with_const(Ins *i, long c)
{
    int ty, a, k, q;
    unsigned long u;
    long c2;
    Ins *d;

    ty = i->ty;
    a = i->a;
    d = fn->def[a];
    u = ty == I32 ? (unsigned long)c & 0xffffffffUL : (unsigned long)c;
    k = log2_of(u);
    switch (i->op) {
    case O_ADD:
        if (c == 0)
            return a;
        if (d && d->op >= O_SLOT && d->op <= O_OUTA)
            return constant_value(d->op, I64, d->sym, d->slot, d->imm + c,
                                  0.0L);
        if (d && d->op == O_ADD && is_const(d->b, &c2)) {
            i->a = d->a;
            i->b = iconst(ty, (long)((unsigned long)c + (unsigned long)c2));
            changed = 1;
        }
        return 0;
    case O_SUB:
        i->op = O_ADD;
        i->b = iconst(ty, (long)-(unsigned long)c);
        return with_const(i, fn->def[i->b]->imm);
    case O_MUL:
        if (c == 0)
            return i->b;
        if (c == 1)
            return a;
        if (c == -1) {
            i->op = O_NEG;
            i->b = 0;
        } else if (k > 0) {
            i->op = O_SHL;
            i->b = iconst(I32, (long)k);
        } else if (d && d->op == O_MUL && is_const(d->b, &c2)) {
            i->a = d->a;
            i->b = iconst(ty, (long)((unsigned long)c * (unsigned long)c2));
        }
        return 0;
    case O_AND:
        if (c == 0)
            return i->b;
        if (c == -1)
            return a;
        if (d && d->op == O_AND && is_const(d->b, &c2)) {
            i->a = d->a;
            i->b = iconst(ty, c & c2);
        }
        return 0;
    case O_OR:
        return c == 0 ? a : c == -1 ? i->b : 0;
    case O_XOR:
        if (c == -1) {
            i->op = O_NOT;
            i->b = 0;
        }
        return c == 0 ? a : 0;
    case O_SHL:
    case O_SHR:
    case O_SAR:
        return (c & (ty == I32 ? 31 : 63)) == 0 ? a : 0;
    case O_UDIV:
        if (u == 0)
            return 0;
        if (k == 0)
            return a;
        if (k > 0) {
            i->op = O_SHR;
            i->b = iconst(I32, (long)k);
            return 0;
        }
        return divide_unsigned(i, a, u);
    case O_UMOD:
        if (u == 0)
            return 0;
        if (k >= 0) {
            i->op = O_AND;
            i->b = iconst(ty, (long)(u - 1));
            return 0;
        }
        q = divide_unsigned(i, a, u);
        q = add_ins(i, O_MUL, ty, q, i->b);
        return add_ins(i, O_SUB, ty, a, q);
    case O_DIV:
        if (c == 0)
            return 0;
        if (c == 1)
            return a;
        if (c == -1) {
            i->op = O_NEG;            /* wraps where idiv would trap */
            i->b = 0;
            return 0;
        }
        return divide_signed(i, a, c);
    case O_MOD:
        if (c == 0)
            return 0;
        if (c == 1 || c == -1)
            return iconst(ty, 0L);
        q = divide_signed(i, a, c);
        q = add_ins(i, O_MUL, ty, q, i->b);
        return add_ins(i, O_SUB, ty, a, q);
    }
    return 0;
}

/* Is the I32 v already what an extension from bits would make it? */
static int is_extended(int v, int bits, int sign)
{
    Ins *d;
    long c;

    d = fn->def[v];
    if (!d)
        return 0;
    switch (d->op) {
    case O_SET: return bits > 1;
    case O_ZEXT8: return bits > 8 || (bits == 8 && !sign);
    case O_SEXT8: return sign && bits >= 8;
    case O_ZEXT16: return bits > 16 || (bits == 16 && !sign);
    case O_SEXT16: return sign && bits >= 16;
    case O_AND:
        return is_const(d->b, &c) && c >= 0
            && c < 1L << (sign ? bits - 1 : bits);
    case O_LOAD:
        switch (d->mt) {
        case T_UCHAR: return bits > 8 || (bits == 8 && !sign);
        case T_SCHAR: return sign && bits >= 8;
        case T_USHORT: return bits > 16 || (bits == 16 && !sign);
        case T_SHORT: return sign && bits >= 16;
        }
    }
    return 0;
}

static long extend_const(int op, long c)
{
    switch (op) {
    case O_SEXT8:
        c &= 255;
        return c >= 128 ? c - 256 : c;
    case O_ZEXT8: return c & 255;
    case O_SEXT16:
        c &= 65535;
        return c >= 32768 ? c - 65536 : c;
    case O_ZEXT16: return c & 65535;
    case O_ZEXT32: return c & 0xffffffffL;
    }
    return c;                         /* SEXT32, and TRUNC by iconst */
}

static int conversion(Ins *i)
{
    long c;
    double p;
    Ins *d;
    long double f;

    d = fn->def[i->a];
    if (i->op >= O_SEXT8 && i->op <= O_TRUNC) {
        if (is_const(i->a, &c))
            return iconst(i->ty, extend_const(i->op, c));
        if (!d)
            return 0;
        if (i->op <= O_ZEXT16) {
            if (fn->type[i->a] == I32
                && is_extended(i->a, i->op <= O_ZEXT8 ? 8 : 16,
                               i->op == O_SEXT8 || i->op == O_SEXT16))
                return i->a;
            /* only the low bits matter */
            if (d->op == O_TRUNC || d->op == O_SEXT32 || d->op == O_ZEXT32
                || ((d->op == O_SEXT16 || d->op == O_ZEXT16))
                || ((d->op == O_SEXT8 || d->op == O_ZEXT8)
                    && i->op <= O_ZEXT8)) {
                i->a = d->a;
                changed = 1;
            }
        } else if (i->op == O_TRUNC
                   && (d->op == O_SEXT32 || d->op == O_ZEXT32)) {
            return d->a;
        }
        return 0;
    }
    if (i->op == O_BITS) {
        if (d && d->op == O_BITS)
            return d->a;
        if (d && d->op == O_FCONST) {
            p = (double)d->fnum;
            memcpy(&c, &p, sizeof c);
            return p == p ? iconst(I64, c) : 0;
        }
        if (is_const(i->a, &c)) {
            memcpy(&p, &c, sizeof p);
            return p == p ? fconst(F64, p) : 0;
        }
        return 0;
    }
    if (i->op == O_F2F && d && d->op == O_FCONST)
        return fconst(i->ty, d->fnum);
    if (i->op == O_F2F && d && d->op == O_F2F && fn->type[d->a] == i->ty
        && d->ty > i->ty)
        return d->a;                  /* widened and narrowed again */
    if (i->op == O_I2F && is_const(i->a, &c)) {
        if (i->ty == F32) {
            if (c < -16777216L || c > 16777216L)
                return 0;             /* would be rounded twice */
            f = c;
        } else {
            f = c;
        }
        return fconst(i->ty, f);
    }
    if (i->op == O_F2I && d && d->op == O_FCONST
        && d->fnum > -9.0e18L && d->fnum < 9.0e18L)
        return iconst(I64, (long)d->fnum);
    return 0;
}

static int float_op(Ins *i)
{
    Ins *a, *b;
    long double x, y, r;
    double p, q;

    a = fn->def[i->a];
    b = i->b ? fn->def[i->b] : NULL;
    if (i->op == O_FNEG) {
        if (a && a->op == O_FNEG)
            return a->a;
        return a && a->op == O_FCONST ? fconst(i->ty, -a->fnum) : 0;
    }
    if (!b || b->op != O_FCONST)
        return 0;
    y = b->fnum;
    if (a && a->op == O_FCONST) {
        x = a->fnum;
        if (i->op == O_FDIV && y == 0.0L)
            return 0;
        if (i->ty == F80) {
            r = i->op == O_FADD ? x + y : i->op == O_FSUB ? x - y
                : i->op == O_FMUL ? x * y : x / y;
        } else {
            p = (double)x;            /* enough for float, too */
            q = (double)y;
            p = i->op == O_FADD ? p + q : i->op == O_FSUB ? p - q
                : i->op == O_FMUL ? p * q : p / q;
            r = p;
        }
        /* leave anything special, or that might have trapped */
        if (r - r != 0.0L || (r > -1e-30L && r < 1e-30L)
            || (i->ty == F32 && (r > 1e30L || r < -1e30L)))
            return 0;
        return fconst(i->ty, r);
    }
    if ((i->op == O_FMUL || i->op == O_FDIV) && y == 1.0L)
        return i->a;
    if (i->op == O_FDIV && i->ty != F80) {
        /* the inverse of a moderate power of two is exact */
        for (x = 1.0L; x < y && x < 1e9L; x = x + x)
            ;
        if (x == y) {
            i->op = O_FMUL;
            i->b = fconst(i->ty, 1.0L / y);
        }
    }
    return 0;
}

/* Simplify the operands of SET and CBR.  Returns 1 or 0 if the outcome is
 * known, else -1. */
static int comparison(Ins *i)
{
    long x, y;
    int t, ca, cb;
    Ins *d, *e;
    Block *b;

    if (i->ty >= F32) {
        d = fn->def[i->a];
        e = fn->def[i->b];
        if (!d || !e || d->op != O_FCONST || e->op != O_FCONST)
            return -1;
        switch (i->cc) {
        case CC_LT: return d->fnum < e->fnum;
        case CC_LE: return d->fnum <= e->fnum;
        case CC_EQ: return d->fnum == e->fnum;
        }
        return d->fnum != e->fnum;
    }
    for (;;) {
        ca = is_const(i->a, &x);
        cb = is_const(i->b, &y);
        if (ca && cb)
            return compare_ints(i->cc, i->ty, x, y);
        if (i->a == i->b)
            return compare_ints(i->cc, i->ty, 0L, 0L);
        if (ca) {
            t = i->a;
            i->a = i->b;
            i->b = t;
            i->cc = swap_cc(i->cc);
            continue;
        }
        if (!cb)
            return -1;
        d = fn->def[i->a];
        if (y == 0 && i->cc == CC_ULT)
            return 0;
        if (y == 0 && i->cc == CC_UGE)
            return 1;
        if (!d || y != 0 || (i->cc != CC_EQ && i->cc != CC_NE))
            return -1;
        if (d->op == O_SEXT32 || d->op == O_ZEXT32) {
            i->a = d->a;
            i->ty = I32;
            i->b = iconst(I32, 0L);
            continue;
        }
        if (d->op != O_SET)
            return -1;
        /* (a cc b) != 0 */
        if (i->cc == CC_EQ) {
            if (i->op == O_CBR) {
                b = i->t;
                i->t = i->f;
                i->f = b;
            } else if (d->ty >= F32) {
                return -1;
            }
        }
        t = i->cc;
        i->cc = d->cc;
        i->ty = d->ty;
        i->a = d->a;
        i->b = d->b;
        if (t == CC_EQ && i->op == O_SET)
            i->cc = invert_cc(i->cc);
        changed = 1;
        if (i->ty >= F32)
            return -1;
    }
}

/* Returns a value that i can be replaced with, or 0; may improve i. */
static int simplify(Ins *i)
{
    long x, y, r;
    int t;
    Ins *d;

    if (i->op >= O_ADD && i->op <= O_MULHU) {
        if (is_const(i->a, &x) && is_const(i->b, &y)
            && fold(i->op, i->ty, x, y, &r))
            return iconst(i->ty, r);
        if (is_commutative(i->op) && is_const(i->a, &x)) {
            t = i->a;
            i->a = i->b;
            i->b = t;
        }
        if (is_const(i->b, &y))
            return with_const(i, y);
        if (i->a == i->b) {
            if (i->op == O_SUB || i->op == O_XOR)
                return iconst(i->ty, 0L);
            if (i->op == O_AND || i->op == O_OR)
                return i->a;
        }
        if (i->op == O_ADD) {
            /* a slot or symbol goes first */
            d = fn->def[i->b];
            if (d && d->op >= O_SLOT && d->op <= O_OUTA) {
                t = i->a;
                i->a = i->b;
                i->b = t;
            }
        }
        return 0;
    }
    switch (i->op) {
    case O_NEG:
    case O_NOT:
        if (is_const(i->a, &x))
            return iconst(i->ty, i->op == O_NOT ? ~x
                          : (long)-(unsigned long)x);
        d = fn->def[i->a];
        return d && d->op == i->op ? d->a : 0;
    case O_SET:
        t = comparison(i);
        return t >= 0 ? iconst(I32, (long)t) : 0;
    case O_FADD: case O_FSUB: case O_FMUL: case O_FDIV: case O_FNEG:
        return float_op(i);
    }
    if ((i->op >= O_SEXT8 && i->op <= O_TRUNC)
        || (i->op >= O_I2F && i->op <= O_BITS))
        return conversion(i);
    return 0;
}

/* ---- memory ---- */

/* Bring the address of a load, store or known value into the form of an
 * object without offset, or a pointer, plus an offset. */
static void split_address(int *base, long *disp)
{
    Ins *d;
    long c;

    for (;;) {
        d = fn->def[*base];
        if (!d)
            return;
        if (d->op >= O_SLOT && d->op <= O_OUTA) {
            if (d->imm) {
                *disp += d->imm;
                *base = constant_value(d->op, I64, d->sym, d->slot, 0L,
                                       0.0L);
            }
            return;
        }
        if (d->op != O_ADD || !is_const(d->b, &c)
            || *disp + c > 0x3fffffffL || *disp + c < -0x3fffffffL)
            return;
        *disp += c;
        *base = d->a;
    }
}

static int may_overlap(int b1, long d1, long s1, int b2, long d2, long s2)
{
    Ins *p, *q;
    int k1, k2;

    if (b1 == b2)
        return d1 < d2 + s2 && d2 < d1 + s1;
    p = fn->def[b1];
    q = fn->def[b2];
    k1 = p && p->op >= O_SLOT && p->op <= O_OUTA ? p->op : 0;
    k2 = q && q->op >= O_SLOT && q->op <= O_OUTA ? q->op : 0;
    if (k1 && k2)
        return 0;                     /* different objects */
    if (k1 == O_OUTA || k2 == O_OUTA)
        return 0;
    if (k1 == O_SLOT)
        return escapes[p->slot];
    if (k2 == O_SLOT)
        return escapes[q->slot];
    return 1;
}

static void forget(MemVal *m, int *n, int base, long disp, long size)
{
    int k, j;

    for (k = j = 0; k < *n; k++)
        if (!may_overlap(m[k].base, m[k].disp, (long)mem_size(m[k].mt),
                         base, disp, size))
            m[j++] = m[k];
    *n = j;
}

/* After a call, only slots that nobody else can know are unchanged. */
static void forget_shared(MemVal *m, int *n)
{
    int k, j;
    Ins *d;

    for (k = j = 0; k < *n; k++) {
        d = slot_of(m[k].base);
        if (d && !escapes[d->slot])
            m[j++] = m[k];
    }
    *n = j;
}

static void remember(MemVal *m, int *n, const Ins *i, int val)
{
    if (*n == MAX_MEM) {
        memmove(m, m + 1, (MAX_MEM - 1) * sizeof *m);
        --*n;
    }
    m[*n].base = i->a;
    m[*n].disp = i->disp;
    m[*n].mt = i->mt;
    m[(*n)++].val = val;
}

static int find_mem(const MemVal *m, int n, const Ins *i)
{
    int k;

    for (k = 0; k < n; k++)
        if (m[k].base == i->a && m[k].disp == i->disp && m[k].mt == i->mt)
            return m[k].val;
    return 0;
}

static void find_escapes(void)
{
    int k, j, *u;
    Ins *i, *d;

    escapes = ir_alloc((size_t)fn->nslots);
    for (k = 0; k < fn->nblocks; k++)
        for (i = fn->block[k]->first; i; i = i->next)
            for (j = 0; (u = use_of(i, j)) != NULL; j++) {
                d = slot_of(*u);
                if (d && !((i->op == O_LOAD || i->op == O_STORE) && j == 0)
                    && i->op != O_MEMCPY)
                    escapes[d->slot] = 1;
            }
}

/* ---- value numbering ---- */

static int is_pure(const Ins *i)
{
    return (i->op >= O_ADD && i->op <= O_SET);
}

static void number_values(void)
{
    enum { SIZE = 4096 };
    Ins **table, *i, *next, *e;
    MemVal *mem;
    Block *b, *s;
    int k, j, n, v, *u, keep;
    unsigned h;
    long y;

    table = ir_alloc(SIZE * sizeof *table);
    mem = ir_alloc((MAX_MEM + 1) * sizeof *mem);
    ncopy = fn->nvregs;
    copy_of = ir_alloc((size_t)ncopy * sizeof *copy_of);
    find_escapes();
    for (k = 0; k < fn->nblocks; k++) {
        b = fn->block[k];
        n = 0;
        if (b->npred == 1 && b->pred[0]->id < k) {
            n = b->pred[0]->nmem;
            if (n)
                memcpy(mem, b->pred[0]->mem, (size_t)n * sizeof *mem);
        }
        for (i = b->first; i; i = next) {
            next = i->next;
            for (j = 0; (u = use_of(i, j)) != NULL; j++)
                if (*u >= NHARD)
                    *u = final_value(*u);
            v = 0;
            if (i->op == O_PHI) {
                for (j = 0; j < i->nargs; j++) {
                    if (i->args[j] == i->dst || i->args[j] == v)
                        continue;
                    if (v)
                        break;
                    v = i->args[j];
                }
                if (j < i->nargs || i->nargs == 0)
                    v = 0;
            } else if (i->op == O_COPY) {
                v = i->a;
            } else if (is_pure(i)) {
                v = simplify(i);
                if (!v) {
                    h = (unsigned)(i->op * 37 + i->ty * 7 + i->cc)
                        + (unsigned)i->a * 101 + (unsigned)i->b * 7919;
                    h = (h ^ h >> 12) % SIZE;
                    e = table[h];
                    if (e && e->op == i->op && e->ty == i->ty
                        && e->cc == i->cc && e->a == i->a && e->b == i->b
                        && dominates(e->block, b))
                        v = e->dst;
                    else
                        table[h] = i;
                }
            } else if (i->op == O_LOAD || i->op == O_STORE) {
                split_address(&i->a, &i->disp);
                if (i->op == O_STORE) {
                    if (!i->vol && find_mem(mem, n, i) == i->b) {
                        remove_ins(i);
                        changed = 1;
                        continue;
                    }
                    forget(mem, &n, i->a, i->disp, (long)mem_size(i->mt));
                    if (!i->vol)
                        remember(mem, &n, i, i->b);
                } else if (!i->vol) {
                    v = find_mem(mem, n, i);
                    if (!v)
                        remember(mem, &n, i, i->dst);
                }
            } else if (i->op == O_CALL) {
                forget_shared(mem, &n);
            } else if (i->op == O_MEMCPY) {
                j = i->a;
                y = 0;
                split_address(&j, &y);
                forget(mem, &n, j, y, i->imm);
            } else if (i->op == O_CBR) {
                j = comparison(i);
                if (j >= 0 || i->t == i->f) {
                    if (j == 0)
                        i->t = i->f;
                    i->op = O_JMP;
                    i->a = i->b = 0;
                    i->f = NULL;
                    changed = 1;
                }
            } else if (i->op == O_JTAB && is_const(i->a, &y)) {
                /* out of range only where control cannot come */
                i->t = i->targets[y >= 0 && y < i->ntargets ? y : 0];
                i->op = O_JMP;
                i->a = 0;
                i->ntargets = 0;
                i->targets = NULL;
                changed = 1;
            }
            if (v) {
                copy_of[i->dst] = v;
                remove_ins(i);
                changed = 1;
            }
        }
        keep = 0;
        for (j = 0; successors(b, &s, j); j++)
            if (s->npred == 1)
                keep = 1;
        b->nmem = keep ? n : 0;
        if (b->nmem) {
            b->mem = ir_alloc((size_t)n * sizeof *b->mem);
            memcpy(b->mem, mem, (size_t)n * sizeof *b->mem);
        }
    }
    /* values that come around loops */
    for (k = 0; k < fn->nblocks; k++)
        for (i = fn->block[k]->first; i; i = i->next)
            for (j = 0; (u = use_of(i, j)) != NULL; j++)
                if (*u >= NHARD)
                    *u = final_value(*u);
}

/* ---- dead code ---- */

static void remove_dead(void)
{
    Ins **work, *i, *next, *d;
    int n, k, j, *u;
    char *read;
    long total;

    /* stores to slots that are never read */
    find_escapes();
    read = ir_alloc((size_t)fn->nslots);
    total = 1;
    for (k = 0; k < fn->nblocks; k++)
        for (i = fn->block[k]->first; i; i = i->next) {
            total++;
            d = slot_of(i->a);
            if (d && (i->op != O_STORE || i->vol) && i->op != O_MEMCPY)
                read[d->slot] = 1;
            d = slot_of(i->b);
            if (d)
                read[d->slot] = 1;
        }
    work = ir_alloc((size_t)total * sizeof *work);
    n = 0;
    for (k = 0; k < fn->nblocks; k++)
        for (i = fn->block[k]->first; i; i = i->next) {
            i->mark = i->op >= O_STORE || i->op == O_PARAM
                || (i->op == O_LOAD && i->vol);
            if (i->op == O_STORE || i->op == O_MEMCPY) {
                d = slot_of(i->a);
                if (d && !i->vol && !escapes[d->slot] && !read[d->slot])
                    i->mark = 0;
            }
            if (i->mark)
                work[n++] = i;
        }
    while (n > 0) {
        i = work[--n];
        for (j = 0; (u = use_of(i, j)) != NULL; j++) {
            d = *u ? fn->def[*u] : NULL;
            if (d && d->block && !d->mark) {
                d->mark = 1;
                work[n++] = d;
            }
        }
    }
    for (k = 0; k < fn->nblocks; k++)
        for (i = fn->block[k]->first; i; i = next) {
            next = i->next;
            if (!i->mark) {
                remove_ins(i);
                changed = 1;
            }
        }
}

/* ---- branches ---- */

static int phi_arg(const Ins *phi, const Block *from)
{
    int k;

    for (k = 0; k < phi->nargs; k++)
        if (phi->from[k] == from)
            return phi->args[k];
    return 0;
}

static void add_phi_arg(Ins *phi, Block *from, int v)
{
    int *args, k;
    Block **f;

    for (k = 0; k < phi->nargs; k++)
        if (phi->from[k] == from) {   /* from an edge since removed */
            phi->args[k] = v;
            return;
        }
    args = ir_alloc((size_t)(phi->nargs + 1) * sizeof *args);
    f = ir_alloc((size_t)(phi->nargs + 1) * sizeof *f);
    for (k = 0; k < phi->nargs; k++) {
        args[k] = phi->args[k];
        f[k] = phi->from[k];
    }
    args[k] = v;
    f[k] = from;
    phi->args = args;
    phi->from = f;
    phi->nargs++;
}

static void redirect(Block *b, Block *from, Block *to)
{
    Ins *i;
    int k;

    i = b->last;
    if (i->t == from)
        i->t = to;
    if (i->f == from)
        i->f = to;
    for (k = 0; k < i->ntargets; k++)
        if (i->targets[k] == from)
            i->targets[k] = to;
    if (i->op == O_CBR && i->t == i->f) {
        i->op = O_JMP;
        i->a = i->b = 0;
        i->f = NULL;
    }
}

static int has_succ(const Block *b, const Block *to)
{
    Block *s;
    int k;

    for (k = 0; successors(b, &s, k); k++)
        if (s == to)
            return 1;
    return 0;
}

/* Let p, which goes to b, go to `to` instead.  The values that the PHIs of
 * `to` get from b are right for p, too, once b's own are translated. */
static int bypass(Block *p, Block *b, Block *to)
{
    Ins *i, *d;
    int v;

    if (to == b)
        return 0;
    if (has_succ(p, to)) {
        for (i = to->first; i && i->op == O_PHI; i = i->next) {
            v = phi_arg(i, b);
            d = fn->def[v];
            if (d && d->block == b && d->op == O_PHI)
                v = phi_arg(d, p);
            if (v != phi_arg(i, p))
                return 0;
        }
    } else {
        for (i = to->first; i && i->op == O_PHI; i = i->next) {
            v = phi_arg(i, b);
            d = fn->def[v];
            if (d && d->block == b && d->op == O_PHI)
                v = phi_arg(d, p);
            add_phi_arg(i, p, v);
        }
    }
    redirect(p, b, to);
    return 1;
}

/* Are b's PHIs used only by its own branch and by PHIs of its successors, as
 * values from b?  Otherwise paths that avoid b would lack them. */
static void find_private(char *private)
{
    int k, j, *u;
    Ins *i, *d;

    for (k = 0; k < fn->nblocks; k++)
        private[k] = 1;
    for (k = 0; k < fn->nblocks; k++)
        for (i = fn->block[k]->first; i; i = i->next)
            for (j = 0; (u = use_of(i, j)) != NULL; j++) {
                d = *u ? fn->def[*u] : NULL;
                if (!d || !d->block || d->op != O_PHI)
                    continue;
                if (i->op == O_PHI ? i->from[j - 2] != d->block
                    : i->block != d->block)
                    private[d->block->id] = 0;
            }
}

static void clean_branches(void)
{
    Block *b, *s, *p;
    Ins *i, *next, *phi, *test;
    char *private;
    int k, j, again, round, v, r;
    long x, y;

    for (round = 0; round < 8; round++) {
        again = 0;
        private = ir_alloc((size_t)fn->nblocks + 1);
        find_private(private);
        for (k = 1; k < fn->nblocks; k++) {
            b = fn->block[k];
            /* skip to the first instruction after the PHIs */
            for (i = b->first; i->op == O_PHI; i = i->next)
                ;
            if (i != b->last || !private[k] || has_succ(b, b))
                continue;
            if (i->op == O_JMP) {
                /* an empty block */
                for (j = 0; j < b->npred; j++)
                    if (has_succ(b->pred[j], b)
                        && bypass(b->pred[j], b, i->t))
                        again = 1;
                continue;
            }
            /* a branch that some way into the block decides */
            if (i->op != O_CBR || i->ty >= F32 || !is_const(i->b, &y))
                continue;
            phi = fn->def[i->a];
            test = i;
            if (!phi || phi->op != O_PHI || phi->block != b)
                continue;
            for (j = 0; j < b->npred; j++) {
                p = b->pred[j];
                v = phi_arg(phi, p);
                if (!v || !is_const(v, &x) || !has_succ(p, b))
                    continue;
                r = compare_ints(test->cc, test->ty, x, y);
                if (bypass(p, b, r ? test->t : test->f))
                    again = 1;
            }
        }
        find_order();
        /* join blocks that always follow each other */
        for (k = 0; k < fn->nblocks; k++) {
            b = fn->block[k];
            if (!b->last)
                continue;
            while (b->last->op == O_JMP && b->last->t->npred == 1
                   && b->last->t != b && b->last->t != fn->entry) {
                s = b->last->t;
                remove_ins(b->last);
                for (i = s->first; i; i = next) {
                    next = i->next;
                    if (i->op == O_PHI) {
                        i->op = O_COPY;
                        i->a = i->args[0];
                        i->nargs = 0;
                    }
                    append(b, i);
                }
                s->first = s->last = NULL;
                s->npred = 0;
                for (j = 0; successors(b, &p, j); j++) {
                    for (i = p->first; i && i->op == O_PHI; i = i->next)
                        for (v = 0; v < i->nargs; v++)
                            if (i->from[v] == s)
                                i->from[v] = b;
                    for (v = 0; v < p->npred; v++)
                        if (p->pred[v] == s)
                            p->pred[v] = b;
                }
                again = 1;
            }
        }
        find_order();
        if (!again)
            return;
        changed = 1;
    }
}

/* ---- loops ---- */

/* The block before a loop, made if there is none. */
static Block *preheader(Block *head)
{
    Block *p, *b;
    Ins *i, *phi, *j;
    int k, n, same;

    p = NULL;
    n = 0;
    for (k = 0; k < head->npred; k++)
        if (!dominates(head, head->pred[k])) {
            p = head->pred[k];
            n++;
        }
    if (n == 1 && p->last->op == O_JMP)
        return p;
    b = new_block();
    j = new_ins(O_JMP, 0, 0, 0, 0);
    j->t = head;
    append(b, j);
    b->depth = head->depth - 1;
    for (i = head->first; i && i->op == O_PHI; i = i->next) {
        phi = new_ins(O_PHI, i->ty, new_vreg(i->ty), 0, 0);
        phi->args = ir_alloc((size_t)n * sizeof *phi->args);
        phi->from = ir_alloc((size_t)n * sizeof *phi->from);
        same = 0;
        for (k = 0; k < i->nargs; k++)
            if (!dominates(head, i->from[k])) {
                phi->args[phi->nargs] = i->args[k];
                phi->from[phi->nargs++] = i->from[k];
            } else {
                i->args[same] = i->args[k];
                i->from[same++] = i->from[k];
            }
        i->nargs = same;
        add_phi_arg(i, b, phi->dst);
        insert_before(j, phi);
    }
    for (k = 0; k < head->npred; k++)
        if (!dominates(head, head->pred[k]))
            redirect(head->pred[k], head, b);
    return b;
}

static int is_invariant(const Ins *i, const int *mark, int id)
{
    int k, v;
    Ins *d;

    for (k = 0; k < 2; k++) {
        v = k ? i->b : i->a;
        if (!v)
            continue;
        d = fn->def[v];
        if (!d)
            return 0;
        if (d->block && d->block->id < fn->nblocks
            && mark[d->block->id] == id)
            return 0;
    }
    return 1;
}

static int worth_moving(const Ins *i)
{
    long c;

    switch (i->op) {
    case O_DIV: case O_MOD: case O_UDIV: case O_UMOD:
        return 0;                     /* might trap */
    case O_TRUNC:
        return 0;
    case O_ADD:
        return !is_const(i->b, &c);   /* folds into addresses */
    }
    return is_pure(i);
}

static void move_invariants(void)
{
    Block **list, *head, *pre, *b;
    int *mark, k, n, j, m, writes, calls, again, total;
    Ins *i, *next, *d;
    int kinds;

    find_loops();
    for (k = fn->nblocks - 1; k > 0; k--)
        if (is_loop(fn->block[k]))
            preheader(fn->block[k]);
    find_order();
    find_loops();
    find_escapes();
    total = fn->nblocks;
    list = ir_alloc((size_t)(total + 1) * sizeof *list);
    mark = ir_alloc((size_t)(total + 1) * sizeof *mark);
    /* inner loops first: their headers come later */
    for (k = total - 1; k > 0; k--) {
        head = fn->block[k];
        if (!is_loop(head))
            continue;
        n = loop_blocks(head, list, mark, k + 1);
        pre = preheader(head);
        writes = calls = 0;
        for (j = 0; j < n; j++)
            for (i = list[j]->first; i; i = i->next) {
                writes += i->op == O_STORE || i->op == O_MEMCPY;
                calls += i->op == O_CALL;
            }
        do {
            again = 0;
            for (j = 0; j < n; j++) {
                b = list[j];
                for (i = b->first; i; i = next) {
                    next = i->next;
                    if (!is_invariant(i, mark, k + 1))
                        continue;
                    if (i->op == O_LOAD && !i->vol) {
                        /* it must be safe to do it early, and nothing in
                         * the loop may change it */
                        d = fn->def[i->a];
                        kinds = d && !d->block ? d->op : 0;
                        if (kinds != O_SLOT && kinds != O_SYM
                            && kinds != O_ARGA && b != head)
                            continue;
                        if (calls && (kinds != O_SLOT || escapes[d->slot]))
                            continue;
                        if (writes) {
                            Ins *w;

                            for (m = 0; m < n; m++) {
                                for (w = list[m]->first; w; w = w->next) {
                                    if (w->op == O_MEMCPY)
                                        break;
                                    if (w->op == O_STORE
                                        && may_overlap(i->a, i->disp,
                                                       (long)mem_size(i->mt),
                                                       w->a, w->disp,
                                                       (long)mem_size(w->mt)))
                                        break;
                                }
                                if (w)
                                    break;
                            }
                            if (m < n)
                                continue;
                        }
                    } else if (!worth_moving(i)) {
                        continue;
                    }
                    remove_ins(i);
                    insert_before(pre->last, i);
                    again = 1;
                    changed = 1;
                }
            }
        } while (again);
    }
}

/* ---- everything ---- */

static void find_used_slots(void)
{
    int k, j, *u;
    Ins *i, *d;

    for (k = 1; k < fn->nslots; k++)
        fn->slot[k].used = 0;
    for (k = 0; k < fn->nblocks; k++)
        for (i = fn->block[k]->first; i; i = i->next)
            for (j = 0; (u = use_of(i, j)) != NULL; j++) {
                d = slot_of(*u);
                if (d)
                    fn->slot[d->slot].used = 1;
            }
}

void optimize(void)
{
    int round;

    find_order();
    find_dominators();
    promote_slots();
    build_ssa();
    for (round = 0; round < 6; round++) {
        changed = 0;
        find_dominators();
        number_values();
        remove_dead();
        clean_branches();
        find_dominators();
        if (promote_slots()) {
            build_ssa();
            changed = 1;
        }
        if (!changed)
            break;
    }
    move_invariants();
    find_order();
    find_dominators();
    number_values();
    remove_dead();
    clean_branches();
    find_loops();
    find_order();
    find_loops();
    find_used_slots();
}
