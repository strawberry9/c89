/* gen.c - the calling convention, data, and simple code generation.
 *
 * Functions normally go through the optimizer (ir.c); this file translates
 * those that it cannot handle, and all with -O0.
 *
 * The simple generator is a stack machine with a few shortcuts.  The value of an expression ends up
 * in %rax (integers and pointers), %xmm0 (float, double) or %st(0) (long
 * double); a struct or union is represented by its address in %rax.
 * Integers narrower than int are kept extended to 32 bits; the upper half
 * of %rax is garbage for 32-bit types.  Up to 128 bytes below %rsp (the
 * red zone) are used as scratch space. */
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include "ir.h"

typedef char Operand[320];

/* The text of a static function is held back until it is known whether
 * anything refers to it. */
typedef struct FnText {
    Sym *sym;
    Buf text;
    Sym **needs;              /* static functions it refers to */
    int nneeds, cap;
    struct FnText *next;
} FnText;

int opt_level = 1;

static Buf *unit, *out;
static FnText *functions, **functions_end, *cur_text;
static int depth;             /* 8-byte words pushed */
static int ret_label;
static long hidden_ret;       /* frame slot of the struct return pointer */
static long save_area;        /* frame slot of the varargs register area */
static int named_gp, named_fp;
static long named_stack;

static const char *const arg64[] = {
    "%rdi", "%rsi", "%rdx", "%rcx", "%r8", "%r9"
};

static void gen(Node *n);
static void branch(Node *n, int sense, int label);

static void number(unsigned long v, int neg)
{
    char s[24];
    int i;

    i = (int)sizeof s;
    do
        s[--i] = (char)('0' + v % 10);
    while ((v /= 10) != 0);
    if (neg)
        s[--i] = '-';
    buf_put(out, s + i, sizeof s - (size_t)i);
}

/* A printf for just %s, %c, %d, %u, %ld, %+ld, %lu and %%; names can be of
 * any length, and most of the compiler's time is spent here. */
static void vemit(const char *fmt, va_list ap)
{
    const char *p;
    long v;

    for (;;) {
        for (p = fmt; *fmt && *fmt != '%'; fmt++)
            ;
        buf_put(out, p, (size_t)(fmt - p));
        if (!*fmt)
            return;
        fmt++;
        p = fmt;
        if (*fmt == '+')
            fmt++;
        if (*fmt == 'l')
            fmt++;
        switch (*fmt++) {
        case '%': buf_putc(out, '%'); break;
        case 's': buf_puts(out, va_arg(ap, const char *)); break;
        case 'c': buf_putc(out, va_arg(ap, int)); break;
        case 'u':
            if (*p == 'l')
                number(va_arg(ap, unsigned long), 0);
            else
                number(va_arg(ap, unsigned), 0);
            break;
        case 'd':
            v = fmt - p > 1 ? va_arg(ap, long) : va_arg(ap, int);
            if (*p == '+' && v >= 0)
                buf_putc(out, '+');
            number(v < 0 ? -(unsigned long)v : (unsigned long)v, v < 0);
            break;
        }
    }
}

void emit(const char *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    vemit(fmt, ap);
    va_end(ap);
}

/* one line, indented */
void emit_line(const char *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    buf_putc(out, '\t');
    vemit(fmt, ap);
    buf_putc(out, '\n');
    va_end(ap);
}

void emit_label(int l)
{
    emit(".L%d:\n", l);
}

static void push(void)
{
    emit_line("pushq %%rax");
    depth++;
}

static void pop(const char *reg)
{
    emit_line("popq %s", reg);
    depth--;
}

static void push_fp(void)
{
    emit_line("subq $8, %%rsp");
    emit_line("movsd %%xmm0, (%%rsp)");
    depth++;
}

static void pop_fp(int reg)
{
    emit_line("movsd (%%rsp), %%xmm%d", reg);
    emit_line("addq $8, %%rsp");
    depth--;
}

static int is_wide(const Type *t)
{
    return t->kind == T_LONG || t->kind == T_ULONG || t->kind == T_PTR;
}

static int fits32(long v)
{
    return v >= -2147483647L - 1 && v <= 2147483647L;
}

void mention(Sym *s)
{
    FnText *f;
    Sym **p;

    if (s->kind != S_FUNC || !s->is_static)
        return;
    f = cur_text;
    if (!f) {
        s->needed = 1;                /* from an initializer */
        return;
    }
    if (f->nneeds && f->needs[f->nneeds - 1] == s)
        return;
    if (f->nneeds == f->cap) {
        f->cap = f->cap ? f->cap * 2 : 8;
        p = xalloc((size_t)f->cap * sizeof *p);
        if (f->nneeds)
            memcpy(p, f->needs, (size_t)f->nneeds * sizeof *p);
        f->needs = p;
    }
    f->needs[f->nneeds++] = s;
}

/* ---- addresses ---- */

static int place(Node *n, Sym **s, long *off);

/* Is n a pointer to a fixed place in the frame or in static storage? */
static int place_ptr(Node *n, Sym **s, long *off)
{
    if (n->kind == N_ADDR)
        return place(n->a, s, off);
    if (n->kind == N_ADD && n->b->kind == N_NUM
        && place_ptr(n->a, s, off)) {
        *off += n->b->num;
        return 1;
    }
    return 0;
}

static int place(Node *n, Sym **s, long *off)
{
    switch (n->kind) {
    case N_VAR:
        *s = n->sym;
        *off = 0;
        return 1;
    case N_MEMBER:
        if (!place(n->a, s, off))
            return 0;
        *off += n->mem->offset;
        return 1;
    case N_DEREF:
        return place_ptr(n->a, s, off);
    }
    return 0;
}

static int fixed_operand(Node *n, char *buf)
{
    Sym *s;
    long off;

    if (!place(n, &s, &off))
        return 0;
    if (!s->is_local)
        mention(s);
    if (s->is_local)
        off += s->offset;
    if (!fits32(off))
        return 0;
    if (s->is_local)
        sprintf(buf, "%ld(%%rbp)", off);
    else if (strlen(s->label) > 200)
        return 0;
    else if (off)
        sprintf(buf, "%s%+ld(%%rip)", s->label, off);
    else
        sprintf(buf, "%s(%%rip)", s->label);
    return 1;
}

/* Make buf an operand for lvalue n, computing into %rax if necessary. */
static void address(Node *n, char *buf)
{
    long off, total;

    if (fixed_operand(n, buf))
        return;
    if (n->kind == N_VAR && !n->sym->is_local) {
        emit_line("leaq %s(%%rip), %%rax", n->sym->label);
        strcpy(buf, "(%rax)");
        return;
    }
    off = 0;
    while (n->kind == N_MEMBER) {
        off += n->mem->offset;
        n = n->a;
    }
    if (n->kind == N_DEREF) {
        n = n->a;
        while (n->kind == N_ADD && n->b->kind == N_NUM) {
            total = off + n->b->num;
            if (!fits32(total) || !fits32(n->b->num))
                break;
            off = total;
            n = n->a;
        }
    } else if (fixed_operand(n, buf)) {
        emit_line("leaq %s, %%rax", buf);
        n = NULL;
    }
    if (n)
        gen(n);        /* a pointer, or a struct value's address */
    if (!fits32(off)) {
        emit_line("movabsq $%ld, %%rcx", off);
        emit_line("addq %%rcx, %%rax");
        off = 0;
    }
    if (off)
        sprintf(buf, "%ld(%%rax)", off);
    else
        strcpy(buf, "(%rax)");
}

static void load_address(Node *n)
{
    Operand m;

    address(n, m);
    if (strcmp(m, "(%rax)") != 0)
        emit_line("leaq %s, %%rax", m);
}

/* An integer that can be used directly as an instruction's source. */
static int operand(Node *n, char *buf)
{
    if (n->kind == N_NUM && fits32(n->num)) {
        sprintf(buf, "$%ld", n->num);
        return 1;
    }
    if (n->kind == N_NUM && n->type->kind == T_UINT) {
        sprintf(buf, "$%ld", (long)(int)n->num);
        return 1;
    }
    if (n->type->kind != T_INT && n->type->kind != T_UINT
        && !is_wide(n->type))
        return 0;
    if (n->kind == N_MEMBER && n->mem->is_bits)
        return 0;
    return (n->kind == N_VAR || n->kind == N_MEMBER || n->kind == N_DEREF)
        && fixed_operand(n, buf);
}

/* If lvalue n is reached through a pointer that sits in memory, load that
 * pointer into %rcx, leaving %rax alone. */
static int via_rcx(Node *n, char *buf)
{
    long off;
    Operand p;

    off = 0;
    while (n->kind == N_MEMBER) {
        off += n->mem->offset;
        n = n->a;
    }
    if (n->kind != N_DEREF)
        return 0;
    n = n->a;
    if (n->kind == N_ADD && n->b->kind == N_NUM && fits32(n->b->num)) {
        off += n->b->num;
        n = n->a;
    }
    if (!fits32(off) || n->kind == N_NUM || !operand(n, p))
        return 0;
    emit_line("movq %s, %%rcx", p);
    sprintf(buf, "%ld(%%rcx)", off);
    return 1;
}

/* ---- loads and stores ---- */

static void load(const Type *t, const char *m)
{
    switch (t->kind) {
    case T_VOID: break;
    case T_CHAR:
    case T_SCHAR: emit_line("movsbl %s, %%eax", m); break;
    case T_UCHAR: emit_line("movzbl %s, %%eax", m); break;
    case T_SHORT: emit_line("movswl %s, %%eax", m); break;
    case T_USHORT: emit_line("movzwl %s, %%eax", m); break;
    case T_INT:
    case T_UINT: emit_line("movl %s, %%eax", m); break;
    case T_LONG:
    case T_ULONG:
    case T_PTR: emit_line("movq %s, %%rax", m); break;
    case T_FLOAT: emit_line("movss %s, %%xmm0", m); break;
    case T_DOUBLE: emit_line("movsd %s, %%xmm0", m); break;
    case T_LDOUBLE: emit_line("fldt %s", m); break;
    default:
        if (strcmp(m, "(%rax)") != 0)
            emit_line("leaq %s, %%rax", m);
    }
}

/* Store a scalar; integers come from %rax. */
static void store(const Type *t, const char *m)
{
    switch (type_size(t)) {
    case 1: emit_line("movb %%al, %s", m); break;
    case 2: emit_line("movw %%ax, %s", m); break;
    case 4:
        emit_line(t->kind == T_FLOAT ? "movss %%xmm0, %s" : "movl %%eax, %s", m);
        break;
    case 8:
        emit_line(t->kind == T_DOUBLE ? "movsd %%xmm0, %s" : "movq %%rax, %s", m);
        break;
    case 16:
        emit_line("fstpt %s", m);
        emit_line("fldt %s", m);
        break;
    }
}

/* Copy size bytes from (%rax) to (%rcx); keeps both when small. */
static void copy_bytes(long size)
{
    long i;

    if (size > 64) {
        emit_line("movq %%rax, %%rsi");
        emit_line("movq %%rcx, %%rdi");
        emit_line("movq $%ld, %%rcx", size / 8);
        emit_line("rep movsq");
        i = size / 8 * 8;
        if (i < size) {
            emit_line("movl $%ld, %%ecx", size - i);
            emit_line("rep movsb");
        }
        return;
    }
    for (i = 0; i + 8 <= size; i += 8) {
        emit_line("movq %ld(%%rax), %%rdx", i);
        emit_line("movq %%rdx, %ld(%%rcx)", i);
    }
    if (i + 4 <= size) {
        emit_line("movl %ld(%%rax), %%edx", i);
        emit_line("movl %%edx, %ld(%%rcx)", i);
        i += 4;
    }
    if (i + 2 <= size) {
        emit_line("movw %ld(%%rax), %%dx", i);
        emit_line("movw %%dx, %ld(%%rcx)", i);
        i += 2;
    }
    if (i < size) {
        emit_line("movb %ld(%%rax), %%dl", i);
        emit_line("movb %%dl, %ld(%%rcx)", i);
    }
}

/* Extend the low m->bit_width bits of %eax. */
static void extend_bits(const Member *m, const Type *t, int skip)
{
    int up;

    up = 32 - m->bit_width - skip;
    if (up)
        emit_line("shll $%d, %%eax", up);
    if (32 - m->bit_width)
        emit_line("%s $%d, %%eax", t->kind == T_UINT ? "shrl" : "sarl",
          32 - m->bit_width);
}

/* Insert %eax into the bit-field at operand s (not based on %rax); the
 * result is the field's new value. */
static void store_bits(const Member *m, const Type *t, const char *s)
{
    unsigned mask;

    if (m->bit_width == 32) {
        emit_line("movl %%eax, %s", s);
        return;
    }
    mask = (1U << m->bit_width) - 1;
    emit_line("movl %%eax, %%edx");
    emit_line("andl $%u, %%edx", mask);
    if (m->bit_off)
        emit_line("shll $%d, %%edx", m->bit_off);
    emit_line("movl %s, %%esi", s);
    emit_line("andl $%d, %%esi", (int)~(mask << m->bit_off));
    emit_line("orl %%edx, %%esi");
    emit_line("movl %%esi, %s", s);
    extend_bits(m, t, 0);
}

static void gen_assign(Node *n)
{
    Node *lhs, *rhs;
    Type *t;
    Operand m, r;
    int k;

    lhs = n->a;
    rhs = n->b;
    t = lhs->type;
    if (is_record(t) || t->kind == T_ARRAY) {
        gen(rhs);
        if (fixed_operand(lhs, m)) {
            emit_line("leaq %s, %%rcx", m);
        } else {
            push();
            load_address(lhs);
            emit_line("movq %%rax, %%rcx");
            pop("%rax");
        }
        if (type_size(t) > 64) {
            emit_line("movq %%rcx, %%rdx");
            copy_bytes(type_size(t));
            emit_line("movq %%rdx, %%rax");
        } else {
            copy_bytes(type_size(t));
            emit_line("movq %%rcx, %%rax");
        }
        return;
    }
    if (lhs->kind == N_MEMBER && lhs->mem->is_bits) {
        gen(rhs);
        if (!fixed_operand(lhs, m) && !via_rcx(lhs, m)) {
            push();
            load_address(lhs);
            emit_line("movq %%rax, %%rcx");
            pop("%rax");
            strcpy(m, "(%rcx)");
        }
        store_bits(lhs->mem, t, m);
        return;
    }
    if (fixed_operand(lhs, m)) {
        gen(rhs);
        store(t, m);
        return;
    }
    if (is_floating(t)) {
        gen(rhs);
        if (via_rcx(lhs, m)) {
            store(t, m);
            return;
        }
        k = t->kind == T_LDOUBLE;
        if (k) {
            emit_line("subq $16, %%rsp");
            emit_line("fstpt (%%rsp)");
            depth += 2;
        } else {
            push_fp();
        }
        load_address(lhs);
        emit_line("movq %%rax, %%rcx");
        if (k) {
            emit_line("fldt (%%rsp)");
            emit_line("addq $16, %%rsp");
            depth -= 2;
        } else {
            pop_fp(0);
        }
        store(t, "(%rcx)");
        return;
    }
    if (operand(rhs, r)) {
        load_address(lhs);
        emit_line("movq %%rax, %%rcx");
        gen(rhs);
        store(t, "(%rcx)");
        return;
    }
    gen(rhs);
    if (!via_rcx(lhs, m)) {
        push();
        load_address(lhs);
        emit_line("movq %%rax, %%rcx");
        pop("%rax");
        strcpy(m, "(%rcx)");
    }
    store(t, m);
}

/* ---- conversions ---- */

static void extend(const Type *t)
{
    switch (t->kind) {
    case T_CHAR:
    case T_SCHAR: emit_line("movsbl %%al, %%eax"); break;
    case T_UCHAR: emit_line("movzbl %%al, %%eax"); break;
    case T_SHORT: emit_line("movswl %%ax, %%eax"); break;
    case T_USHORT: emit_line("movzwl %%ax, %%eax"); break;
    }
}

static void int_to_float(const Type *from, const Type *to)
{
    char s;
    int l1, l2;

    if (!is_wide(from)) {
        if (from->kind == T_UINT)
            emit_line("movl %%eax, %%eax");
        else
            emit_line("cltq");
    }
    if (to->kind == T_LDOUBLE) {
        emit_line("movq %%rax, -8(%%rsp)");
        emit_line("fildq -8(%%rsp)");
        if (from->kind == T_ULONG) {
            l1 = new_label();
            emit_line("testq %%rax, %%rax");
            emit_line("jns .L%d", l1);
            emit_line("movl $0x5f800000, -8(%%rsp)");      /* 2^64 */
            emit_line("fadds -8(%%rsp)");
            emit_label(l1);
        }
        return;
    }
    s = to->kind == T_FLOAT ? 's' : 'd';
    if (from->kind != T_ULONG) {
        emit_line("cvtsi2s%cq %%rax, %%xmm0", s);
        return;
    }
    l1 = new_label();
    l2 = new_label();
    emit_line("testq %%rax, %%rax");
    emit_line("js .L%d", l1);
    emit_line("cvtsi2s%cq %%rax, %%xmm0", s);
    emit_line("jmp .L%d", l2);
    emit_label(l1);
    emit_line("movq %%rax, %%rcx");           /* halve, keeping a sticky bit */
    emit_line("shrq %%rax");
    emit_line("andl $1, %%ecx");
    emit_line("orq %%rcx, %%rax");
    emit_line("cvtsi2s%cq %%rax, %%xmm0", s);
    emit_line("adds%c %%xmm0, %%xmm0", s);
    emit_label(l2);
}

/* st(0) to a signed 64-bit integer in %rax, truncating */
static void x87_to_long(void)
{
    emit_line("fnstcw -2(%%rsp)");
    emit_line("movzwl -2(%%rsp), %%eax");
    emit_line("orl $0xc00, %%eax");
    emit_line("movw %%ax, -4(%%rsp)");
    emit_line("fldcw -4(%%rsp)");
    emit_line("fistpq -16(%%rsp)");
    emit_line("fldcw -2(%%rsp)");
    emit_line("movq -16(%%rsp), %%rax");
}

static void float_to_int(const Type *from, const Type *to)
{
    int l1, l2;
    char s;

    if (from->kind == T_LDOUBLE) {
        if (to->kind != T_ULONG) {
            x87_to_long();
        } else {
            l1 = new_label();
            l2 = new_label();
            emit_line("movl $0x5f000000, -8(%%rsp)");      /* 2^63 */
            emit_line("flds -8(%%rsp)");
            emit_line("fucomip %%st(1), %%st");
            emit_line("jbe .L%d", l1);
            x87_to_long();
            emit_line("jmp .L%d", l2);
            emit_label(l1);
            emit_line("fsubs -8(%%rsp)");
            x87_to_long();
            emit_line("btcq $63, %%rax");
            emit_label(l2);
        }
    } else {
        s = from->kind == T_FLOAT ? 's' : 'd';
        if (to->kind != T_ULONG) {
            emit_line("cvtts%c2siq %%xmm0, %%rax", s);
        } else {
            l1 = new_label();
            l2 = new_label();
            if (s == 's') {
                emit_line("movl $0x5f000000, %%eax");
                emit_line("movd %%eax, %%xmm1");
            } else {
                emit_line("movabsq $0x43e0000000000000, %%rax");
                emit_line("movq %%rax, %%xmm1");
            }
            emit_line("comis%c %%xmm1, %%xmm0", s);
            emit_line("jae .L%d", l1);
            emit_line("cvtts%c2siq %%xmm0, %%rax", s);
            emit_line("jmp .L%d", l2);
            emit_label(l1);
            emit_line("subs%c %%xmm1, %%xmm0", s);
            emit_line("cvtts%c2siq %%xmm0, %%rax", s);
            emit_line("btcq $63, %%rax");
            emit_label(l2);
        }
    }
    extend(to);
}

static void convert(const Type *from, const Type *to)
{
    if (to->kind == T_VOID) {
        if (from->kind == T_LDOUBLE)
            emit_line("fstp %%st(0)");
        return;
    }
    if (is_floating(from)) {
        if (!is_floating(to)) {
            float_to_int(from, to);
        } else if (from->kind == to->kind) {
            ;
        } else if (to->kind == T_LDOUBLE) {
            if (from->kind == T_FLOAT) {
                emit_line("movss %%xmm0, -8(%%rsp)");
                emit_line("flds -8(%%rsp)");
            } else {
                emit_line("movsd %%xmm0, -8(%%rsp)");
                emit_line("fldl -8(%%rsp)");
            }
        } else if (from->kind == T_LDOUBLE) {
            if (to->kind == T_FLOAT) {
                emit_line("fstps -8(%%rsp)");
                emit_line("movss -8(%%rsp), %%xmm0");
            } else {
                emit_line("fstpl -8(%%rsp)");
                emit_line("movsd -8(%%rsp), %%xmm0");
            }
        } else if (to->kind == T_FLOAT) {
            emit_line("cvtsd2ss %%xmm0, %%xmm0");
        } else {
            emit_line("cvtss2sd %%xmm0, %%xmm0");
        }
        return;
    }
    if (is_floating(to)) {
        int_to_float(from, to);
        return;
    }
    if (!is_wide(to)) {
        if (from->kind != to->kind)
            extend(to);
    } else if (!is_wide(from)) {
        if (from->kind == T_UINT)
            emit_line("movl %%eax, %%eax");
        else
            emit_line("cltq");
    }
}

/* ---- arithmetic ---- */

static void load_int(long v, const Type *t)
{
    if (!is_wide(t))
        v = (long)(unsigned)v;
    if (v == 0)
        emit_line("xorl %%eax, %%eax");
    else if (v > 0 && v <= 0xffffffffL)
        emit_line("movl $%ld, %%eax", v);
    else if (fits32(v))
        emit_line("movq $%ld, %%rax", v);
    else
        emit_line("movabsq $%ld, %%rax", v);
}

static void load_float(Node *n)
{
    float f;
    double d;
    unsigned u;
    unsigned long v;
    unsigned short e;
    char b[16];

    if (n->type->kind == T_FLOAT) {
        f = (float)n->fnum;
        memcpy(&u, &f, 4);
        if (u == 0) {
            emit_line("xorps %%xmm0, %%xmm0");
            return;
        }
        emit_line("movl $%u, %%eax", u);
        emit_line("movd %%eax, %%xmm0");
    } else if (n->type->kind == T_DOUBLE) {
        d = (double)n->fnum;
        memcpy(&v, &d, 8);
        if (v == 0) {
            emit_line("xorps %%xmm0, %%xmm0");
            return;
        }
        emit_line("movabsq $%lu, %%rax", v);
        emit_line("movq %%rax, %%xmm0");
    } else {
        memcpy(b, &n->fnum, 10);
        memcpy(&v, b, 8);
        memcpy(&e, b + 8, 2);
        emit_line("movabsq $%lu, %%rax", v);
        emit_line("movq %%rax, -16(%%rsp)");
        emit_line("movw $%u, -8(%%rsp)", (unsigned)e);
        emit_line("fldt -16(%%rsp)");
    }
}

/* a in %st(1) and b in %st(0), or a in %xmm0 and b in %xmm1 */
static void gen_float_binary(Node *n)
{
    int k;
    char s;

    k = n->a->type->kind;
    if (k == T_LDOUBLE) {
        gen(n->b);
        emit_line("subq $16, %%rsp");
        emit_line("fstpt (%%rsp)");
        depth += 2;
        gen(n->a);
        emit_line("fldt (%%rsp)");
        emit_line("addq $16, %%rsp");
        depth -= 2;
        switch (n->kind) {
        case N_ADD: emit_line("faddp"); return;
        case N_SUB: emit_line("fsubrp"); return;
        case N_MUL: emit_line("fmulp"); return;
        case N_DIV: emit_line("fdivrp"); return;
        }
        emit_line("fucomip %%st(1), %%st");
        emit_line("fstp %%st(0)");
    } else {
        s = k == T_FLOAT ? 's' : 'd';
        gen(n->b);
        push_fp();
        gen(n->a);
        pop_fp(1);
        switch (n->kind) {
        case N_ADD: emit_line("adds%c %%xmm1, %%xmm0", s); return;
        case N_SUB: emit_line("subs%c %%xmm1, %%xmm0", s); return;
        case N_MUL: emit_line("muls%c %%xmm1, %%xmm0", s); return;
        case N_DIV: emit_line("divs%c %%xmm1, %%xmm0", s); return;
        }
        emit_line("ucomis%c %%xmm0, %%xmm1", s);
    }
    /* the flags compare b with a; unordered sets ZF, PF and CF */
    switch (n->kind) {
    case N_LT: emit_line("seta %%al"); break;
    case N_LE: emit_line("setae %%al"); break;
    case N_EQ:
        emit_line("sete %%al");
        emit_line("setnp %%cl");
        emit_line("andb %%cl, %%al");
        break;
    case N_NE:
        emit_line("setne %%al");
        emit_line("setp %%cl");
        emit_line("orb %%cl, %%al");
        break;
    }
    emit_line("movzbl %%al, %%eax");
}

static int log2_of(long v)
{
    int i;

    if (v <= 0 || (v & (v - 1)))
        return -1;
    for (i = 0; v > 1; v >>= 1)
        i++;
    return i;
}

/* Evaluate a into %rax and make r an operand for b. */
static void two_operands(Node *a, Node *b, char *r)
{
    if (operand(b, r)) {
        gen(a);
        return;
    }
    gen(b);
    push();
    gen(a);
    pop("%rcx");
    strcpy(r, is_wide(b->type) ? "%rcx" : "%ecx");
}

/* Compare; returns the condition code suffix that means true. */
static const char *compare(Node *n)
{
    Operand r;
    int w, u;

    two_operands(n->a, n->b, r);
    w = is_wide(n->a->type);
    u = is_unsigned(n->a->type);
    if (strcmp(r, "$0") == 0 && (n->kind == N_EQ || n->kind == N_NE))
        emit_line(w ? "testq %%rax, %%rax" : "testl %%eax, %%eax");
    else
        emit_line(w ? "cmpq %s, %%rax" : "cmpl %s, %%eax", r);
    switch (n->kind) {
    case N_LT: return u ? "b" : "l";
    case N_LE: return u ? "be" : "le";
    case N_EQ: return "e";
    }
    return "ne";
}

static const char *negated(const char *cc)
{
    static const char *const pairs[][2] = {
        {"b", "ae"}, {"l", "ge"}, {"be", "a"}, {"le", "g"}, {"e", "ne"},
        {"ne", "e"}
    };
    int i;

    for (i = 0; strcmp(pairs[i][0], cc) != 0; i++)
        ;
    return pairs[i][1];
}

static void gen_binary(Node *n)
{
    Operand r;
    const char *a, *cc;
    int w, u, k;
    char s;

    if (is_floating(n->a->type)) {
        gen_float_binary(n);
        return;
    }
    if (n->kind >= N_LT && n->kind <= N_NE) {
        cc = compare(n);
        emit_line("set%s %%al", cc);
        emit_line("movzbl %%al, %%eax");
        return;
    }
    w = is_wide(n->type);
    u = is_unsigned(n->type);
    s = w ? 'q' : 'l';
    a = w ? "%rax" : "%eax";
    k = n->b->kind == N_NUM ? log2_of(n->b->num) : -1;
    if (n->kind == N_SHL || n->kind == N_SHR) {
        two_operands(n->a, n->b, r);
        if (r[0] != '$') {
            if (r[0] != '%')
                emit_line("movl %s, %%ecx", r);
            strcpy(r, "%cl");
        }
        emit_line("%s%c %s, %s", n->kind == N_SHL ? "shl" : u ? "shr" : "sar", s,
          r, a);
        return;
    }
    if (n->kind == N_MUL && k >= 0) {
        gen(n->a);
        if (k)
            emit_line("shl%c $%d, %s", s, k, a);
        return;
    }
    if (n->kind == N_DIV && u && k >= 0) {
        gen(n->a);
        if (k)
            emit_line("shr%c $%d, %s", s, k, a);
        return;
    }
    two_operands(n->a, n->b, r);
    switch (n->kind) {
    case N_ADD: emit_line("add%c %s, %s", s, r, a); break;
    case N_SUB: emit_line("sub%c %s, %s", s, r, a); break;
    case N_MUL: emit_line("imul%c %s, %s", s, r, a); break;
    case N_AND: emit_line("and%c %s, %s", s, r, a); break;
    case N_OR: emit_line("or%c %s, %s", s, r, a); break;
    case N_XOR: emit_line("xor%c %s, %s", s, r, a); break;
    case N_DIV:
    case N_MOD:
        if (r[0] != '%')
            emit_line("mov%c %s, %s", s, r, w ? "%rcx" : "%ecx");
        if (u) {
            emit_line("xorl %%edx, %%edx");
            emit_line("div%c %s", s, w ? "%rcx" : "%ecx");
        } else {
            emit_line(w ? "cqto" : "cltd");
            emit_line("idiv%c %s", s, w ? "%rcx" : "%ecx");
        }
        if (n->kind == N_MOD)
            emit_line("movq %%rdx, %%rax");
        break;
    }
}

/* Set the zero flag if the value of type t is zero. */
static void test_value(const Type *t)
{
    switch (t->kind) {
    case T_LDOUBLE:
        emit_line("fldz");
        emit_line("fucomip %%st(1), %%st");
        emit_line("fstp %%st(0)");
        break;
    case T_FLOAT:
        emit_line("xorps %%xmm1, %%xmm1");
        emit_line("ucomiss %%xmm1, %%xmm0");
        break;
    case T_DOUBLE:
        emit_line("xorps %%xmm1, %%xmm1");
        emit_line("ucomisd %%xmm1, %%xmm0");
        break;
    default:
        emit_line(is_wide(t) ? "testq %%rax, %%rax" : "testl %%eax, %%eax");
        return;
    }
    emit_line("setne %%al");
    emit_line("setp %%cl");
    emit_line("orb %%cl, %%al");              /* a NaN is not zero */
}

/* Jump to label if the truth value of n equals sense. */
static void branch(Node *n, int sense, int label)
{
    int skip;
    const char *cc;

    switch (n->kind) {
    case N_NUM:
        if ((n->num != 0) == sense)
            emit_line("jmp .L%d", label);
        return;
    case N_NOT:
        branch(n->a, !sense, label);
        return;
    case N_ANDAND:
    case N_OROR:
        if ((n->kind == N_OROR) == sense) {
            branch(n->a, sense, label);
            branch(n->b, sense, label);
        } else {
            skip = new_label();
            branch(n->a, !sense, skip);
            branch(n->b, sense, label);
            emit_label(skip);
        }
        return;
    case N_LT:
    case N_LE:
    case N_EQ:
    case N_NE:
        if (!is_floating(n->a->type)) {
            cc = compare(n);
            emit_line("j%s .L%d", sense ? cc : negated(cc), label);
            return;
        }
    }
    gen(n);
    test_value(n->type);
    emit_line("j%s .L%d", sense ? "ne" : "e", label);
}

/* ---- calls ---- */

static int merge(int a, int b)
{
    if (a == b || b == C_NONE)
        return a;
    if (a == C_NONE)
        return b;
    if (a == C_MEM || b == C_MEM)
        return C_MEM;
    if (a == C_INT || b == C_INT)
        return C_INT;
    return C_MEM;                     /* x87 mixed with SSE */
}

static void classify_part(const Type *t, long off, int *cls)
{
    Member *m;
    long i;
    int w;

    if (is_record(t)) {
        for (m = t->rec->members; m; m = m->next) {
            if (m->is_bits) {
                if (m->name) {
                    w = (int)((off + m->offset) * 8 + m->bit_off) / 64;
                    cls[w] = merge(cls[w], C_INT);
                }
            } else {
                classify_part(m->type, off + m->offset, cls);
            }
        }
    } else if (t->kind == T_ARRAY) {
        for (i = 0; i < t->len; i++)
            classify_part(t->base, off + i * type_size(t->base), cls);
    } else if (t->kind == T_LDOUBLE) {
        cls[0] = merge(cls[0], C_X87);
        cls[1] = merge(cls[1], C_X87);
    } else {
        cls[off / 8] = merge(cls[off / 8], is_floating(t) ? C_SSE : C_INT);
    }
}

/* Classify a type by the ABI.  Returns the number of eightbytes; *gp and
 * *fp count registers.  C_MEM in cls[0] means memory. */
int classify(const Type *t, int *cls, int *gp, int *fp)
{
    int i, n;

    cls[0] = cls[1] = C_NONE;
    *gp = *fp = 0;
    n = (int)((type_size(t) + 7) / 8);
    if (type_size(t) > 16) {
        cls[0] = C_MEM;
        return n;
    }
    classify_part(t, 0, cls);
    if (cls[0] == C_MEM || cls[1] == C_MEM
        || (cls[1] == C_X87 && cls[0] != C_X87)) {
        cls[0] = C_MEM;
        return n;
    }
    for (i = 0; i < n; i++) {
        if (cls[i] == C_NONE)
            cls[i] = C_SSE;           /* only padding */
        if (cls[i] == C_INT)
            ++*gp;
        else if (cls[i] == C_SSE)
            ++*fp;
    }
    return n;
}

/* Assign the next argument its place. */
void locate(const Type *t, ArgState *st, ArgLoc *loc)
{
    int gp, fp, n;
    long align;

    n = classify(t, loc->cls, &gp, &fp);
    if (loc->cls[0] != C_MEM && loc->cls[0] != C_X87
        && st->gp + gp <= 6 && st->fp + fp <= 8) {
        st->gp += gp;
        st->fp += fp;
        loc->n = n;
        return;
    }
    align = type_align(t) > 8 ? 16 : 8;
    st->stack = (st->stack + align - 1) / align * align;
    loc->n = 0;
    loc->off = st->stack;
    st->stack += (type_size(t) + 7) / 8 * 8;
}

/* Put a struct whose address is in %rax into its return registers. */
static void load_return(const Type *t)
{
    int cls[2], gp, fp, n, i;
    static const char *const regs[] = {"%rax", "%rdx"};

    n = classify(t, cls, &gp, &fp);
    if (cls[0] == C_MEM) {
        emit_line("movq %ld(%%rbp), %%rcx", hidden_ret);
        copy_bytes(type_size(t));
        emit_line("movq %ld(%%rbp), %%rax", hidden_ret);
        return;
    }
    if (cls[0] == C_X87) {
        emit_line("fldt (%%rax)");
        return;
    }
    emit_line("leaq -16(%%rsp), %%rcx");
    copy_bytes(type_size(t));
    gp = fp = 0;
    for (i = 0; i < n; i++)
        if (cls[i] == C_INT)
            emit_line("movq %d(%%rsp), %s", i * 8 - 16, regs[gp++]);
        else
            emit_line("movsd %d(%%rsp), %%xmm%d", i * 8 - 16, fp++);
}

/* Store a struct returned in registers to the frame at off. */
static void save_return(const Type *t, long off)
{
    int cls[2], gp, fp, n, i;
    static const char *const regs[] = {"%rax", "%rdx"};

    n = classify(t, cls, &gp, &fp);
    if (cls[0] == C_X87)
        emit_line("fstpt %ld(%%rbp)", off);
    else if (cls[0] != C_MEM) {
        gp = fp = 0;
        for (i = 0; i < n; i++)
            if (cls[i] == C_INT)
                emit_line("movq %s, %ld(%%rbp)", regs[gp++], off + i * 8);
            else
                emit_line("movsd %%xmm%d, %ld(%%rbp)", fp++, off + i * 8);
    }
    emit_line("leaq %ld(%%rbp), %%rax", off);
}

int returns_in_memory(const Type *t)
{
    int cls[2], gp, fp;

    if (!is_record(t))
        return 0;
    classify(t, cls, &gp, &fp);
    return cls[0] == C_MEM;
}

static void gen_call(Node *n)
{
    ArgState st;
    ArgLoc *locs;
    Node *a, **args, *fn;
    Type *ft;
    int count, i, j, gp, fp, hidden, direct;
    long area, size;
    Operand m;

    count = 0;
    for (a = n->b; a; a = a->next)
        count++;
    locs = xalloc((size_t)(count + 1) * sizeof *locs);
    args = xalloc((size_t)(count + 1) * sizeof *args);
    hidden = returns_in_memory(n->type);
    st.gp = hidden;
    st.fp = 0;
    st.stack = 0;
    for (a = n->b, i = 0; a; a = a->next, i++) {
        args[i] = a;
        locate(a->type, &st, &locs[i]);
    }
    area = st.stack;
    if ((depth + area / 8) % 2)
        area += 8;
    if (area)
        emit_line("subq $%ld, %%rsp", area);
    depth += (int)(area / 8);
    for (i = 0; i < count; i++) {
        if (locs[i].n)
            continue;
        gen(args[i]);
        sprintf(m, "%ld(%%rsp)", locs[i].off);
        if (is_record(args[i]->type)) {
            emit_line("leaq %s, %%rcx", m);
            copy_bytes(type_size(args[i]->type));
        } else if (is_floating(args[i]->type)) {
            if (args[i]->type->kind == T_LDOUBLE)
                emit_line("fstpt %s", m);
            else
                store(args[i]->type, m);
        } else {
            emit_line("movq %%rax, %s", m);
        }
    }
    for (i = count - 1; i >= 0; i--) {
        if (!locs[i].n)
            continue;
        gen(args[i]);
        if (is_record(args[i]->type)) {
            emit_line("subq $%d, %%rsp", locs[i].n * 8);
            depth += locs[i].n;
            emit_line("movq %%rsp, %%rcx");
            size = type_size(args[i]->type);
            copy_bytes(size);
        } else if (is_floating(args[i]->type)) {
            push_fp();
        } else {
            push();
        }
    }
    fn = n->a;
    ft = fn->type->base;
    direct = fn->kind == N_ADDR && fn->a->kind == N_VAR
        && fn->a->sym->kind == S_FUNC;
    if (!direct) {
        gen(fn);
        emit_line("movq %%rax, %%r11");
    }
    gp = fp = 0;
    if (hidden)
        emit_line("leaq %ld(%%rbp), %s", n->sym->offset, arg64[gp++]);
    for (i = 0; i < count; i++)
        for (j = 0; j < locs[i].n; j++)
            if (locs[i].cls[j] == C_INT)
                pop(arg64[gp++]);
            else
                pop_fp(fp++);
    if (ft->variadic || ft->oldstyle)
        emit_line("movl $%d, %%eax", fp);
    if (direct) {
        mention(fn->a->sym);
        emit_line("call %s", fn->a->sym->label);
    } else {
        emit_line("call *%%r11");
    }
    if (area)
        emit_line("addq $%ld, %%rsp", area);
    depth -= (int)(area / 8);
    if (is_record(n->type))
        save_return(n->type, n->sym->offset);
    else
        extend(n->type);
}

static void gen_va_start(Node *n)
{
    gen(n->a);
    emit_line("movl $%d, (%%rax)", named_gp * 8);
    emit_line("movl $%d, 4(%%rax)", 48 + named_fp * 16);
    emit_line("leaq %ld(%%rbp), %%rcx", 16 + named_stack);
    emit_line("movq %%rcx, 8(%%rax)");
    emit_line("leaq %ld(%%rbp), %%rcx", save_area);
    emit_line("movq %%rcx, 16(%%rax)");
}

/* Leaves the address of the next argument in %rax. */
static void gen_va_arg(Node *n)
{
    Type *t;
    int cls[2], gp, fp, k, i, stack, done;

    t = n->type->base;
    gen(n->a);
    emit_line("movq %%rax, %%rdx");
    k = classify(t, cls, &gp, &fp);
    stack = new_label();
    done = new_label();
    if (cls[0] != C_MEM && cls[0] != C_X87) {
        if (gp) {
            emit_line("cmpl $%d, (%%rdx)", 48 - gp * 8);
            emit_line("ja .L%d", stack);
        }
        if (fp) {
            emit_line("cmpl $%d, 4(%%rdx)", 176 - fp * 16);
            emit_line("ja .L%d", stack);
        }
        for (i = 0; i < k; i++) {
            emit_line("movl %s(%%rdx), %%eax", cls[i] == C_INT ? "" : "4");
            emit_line("addq 16(%%rdx), %%rax");
            emit_line("addl $%d, %s(%%rdx)", cls[i] == C_INT ? 8 : 16,
              cls[i] == C_INT ? "" : "4");
            if (n->sym) {
                emit_line("movq (%%rax), %%rcx");
                emit_line("movq %%rcx, %ld(%%rbp)", n->sym->offset + i * 8);
            }
        }
        if (n->sym)
            emit_line("leaq %ld(%%rbp), %%rax", n->sym->offset);
        emit_line("jmp .L%d", done);
    }
    emit_label(stack);
    emit_line("movq 8(%%rdx), %%rax");
    if (type_align(t) > 8) {
        emit_line("addq $15, %%rax");
        emit_line("andq $-16, %%rax");
    }
    emit_line("leaq %ld(%%rax), %%rcx", (type_size(t) + 7) / 8 * 8);
    emit_line("movq %%rcx, 8(%%rdx)");
    emit_label(done);
}

/* ---- expressions ---- */

/* Evaluate for side effects only. */
static void gen_void(Node *n)
{
    gen(n);
    if (n->type->kind == T_LDOUBLE)
        emit_line("fstp %%st(0)");
}

static void gen(Node *n)
{
    Operand m;
    int l1, l2;

    switch (n->kind) {
    case N_NUM:
        load_int(n->num, n->type);
        return;
    case N_FNUM:
        load_float(n);
        return;
    case N_VAR:
    case N_DEREF:
        address(n, m);
        load(n->type, m);
        return;
    case N_MEMBER:
        address(n, m);
        if (n->mem->is_bits) {
            emit_line("movl %s, %%eax", m);
            extend_bits(n->mem, n->type, n->mem->bit_off);
        } else {
            load(n->type, m);
        }
        return;
    case N_ADDR:
        load_address(n->a);
        return;
    case N_CAST:
        gen(n->a);
        convert(n->a->type, n->type);
        return;
    case N_NEG:
        gen(n->a);
        switch (n->type->kind) {
        case T_FLOAT:
            emit_line("movl $0x80000000, %%eax");
            emit_line("movd %%eax, %%xmm1");
            emit_line("xorps %%xmm1, %%xmm0");
            break;
        case T_DOUBLE:
            emit_line("movabsq $0x8000000000000000, %%rax");
            emit_line("movq %%rax, %%xmm1");
            emit_line("xorps %%xmm1, %%xmm0");
            break;
        case T_LDOUBLE: emit_line("fchs"); break;
        default:
            emit_line(is_wide(n->type) ? "negq %%rax" : "negl %%eax");
        }
        return;
    case N_BITNOT:
        gen(n->a);
        emit_line("notq %%rax");
        return;
    case N_NOT:
    case N_ANDAND:
    case N_OROR:
        l1 = new_label();
        l2 = new_label();
        branch(n, 0, l1);
        emit_line("movl $1, %%eax");
        emit_line("jmp .L%d", l2);
        emit_label(l1);
        emit_line("xorl %%eax, %%eax");
        emit_label(l2);
        return;
    case N_COND:
        l1 = new_label();
        l2 = new_label();
        branch(n->a, 0, l1);
        gen(n->b);
        emit_line("jmp .L%d", l2);
        emit_label(l1);
        gen(n->c);
        emit_label(l2);
        return;
    case N_COMMA:
        gen_void(n->a);
        gen(n->b);
        return;
    case N_ASSIGN:
        gen_assign(n);
        return;
    case N_CALL:
        gen_call(n);
        return;
    case N_VASTART:
        gen_va_start(n);
        return;
    case N_VAARG:
        gen_va_arg(n);
        return;
    }
    gen_binary(n);
}

/* ---- statements ---- */

static void gen_switch(Node *n)
{
    struct Case *c;
    int w;

    gen(n->a);
    w = is_wide(n->a->type);
    for (c = n->cases; c; c = c->next) {
        if (!w) {
            emit_line("cmpl $%d, %%eax", (int)c->value);
        } else if (fits32(c->value)) {
            emit_line("cmpq $%ld, %%rax", c->value);
        } else {
            emit_line("movabsq $%ld, %%rcx", c->value);
            emit_line("cmpq %%rcx, %%rax");
        }
        emit_line("je .L%d", c->label);
    }
    emit_line("jmp .L%d", n->label ? n->label : n->brk);
}

static void gen_stmt(Node *n)
{
    int l1, l2;

    switch (n->kind) {
    case N_EXPR:
        gen_void(n->a);
        break;
    case N_BLOCK:
        for (n = n->a; n; n = n->next)
            gen_stmt(n);
        break;
    case N_IF:
        l1 = new_label();
        branch(n->a, 0, l1);
        gen_stmt(n->b);
        if (n->c) {
            l2 = new_label();
            emit_line("jmp .L%d", l2);
            emit_label(l1);
            gen_stmt(n->c);
            emit_label(l2);
        } else {
            emit_label(l1);
        }
        break;
    case N_LOOP:
        l1 = new_label();
        if (!n->post && n->a)
            branch(n->a, 0, n->brk);
        emit_label(l1);
        gen_stmt(n->c);
        emit_label(n->cont);
        if (n->b)
            gen_void(n->b);
        if (n->a)
            branch(n->a, 1, l1);
        else
            emit_line("jmp .L%d", l1);
        emit_label(n->brk);
        break;
    case N_SWITCH:
        gen_switch(n);
        gen_stmt(n->b);
        emit_label(n->brk);
        break;
    case N_LABEL:
        emit_label(n->label);
        break;
    case N_JUMP:
        emit_line("jmp .L%d", n->label);
        break;
    case N_RETURN:
        if (n->a) {
            gen(n->a);
            if (is_record(n->a->type))
                load_return(n->a->type);
        }
        emit_line("jmp .L%d", ret_label);
        break;
    }
}

/* ---- functions ---- */

static void spill_params(Func *f)
{
    ArgState st;
    ArgLoc loc;
    Param *p;
    Sym *s;
    Type *t;
    int i, j, gp, fp, from_double;
    Operand m;

    st.gp = returns_in_memory(f->sym->type->base);
    st.fp = 0;
    st.stack = 0;
    if (st.gp)
        emit_line("movq %%rdi, %ld(%%rbp)", hidden_ret);
    for (p = f->params, i = 0; p; p = p->next, i++) {
        s = f->param_syms[i];
        from_double = p->type->kind == T_FLOAT && f->sym->type->oldstyle;
        t = from_double ? ty_double : p->type;
        gp = st.gp;
        fp = st.fp;
        locate(t, &st, &loc);
        if (from_double) {
            if (loc.n)
                emit_line("cvtsd2ss %%xmm%d, %%xmm%d", fp, fp);
            else
                emit_line("cvtsd2ss %ld(%%rbp), %%xmm15", loc.off + 16);
            emit_line("movss %%xmm%d, %ld(%%rbp)", loc.n ? fp : 15, s->offset);
            continue;
        }
        if (!loc.n) {
            s->offset = loc.off + 16;
            continue;
        }
        if (is_record(t) || type_size(t) == 8) {
            for (j = 0; j < loc.n; j++)
                if (loc.cls[j] == C_INT)
                    emit_line("movq %s, %ld(%%rbp)", arg64[gp++],
                      s->offset + j * 8);
                else
                    emit_line("movsd %%xmm%d, %ld(%%rbp)", fp++,
                      s->offset + j * 8);
        } else if (t->kind == T_FLOAT) {
            emit_line("movss %%xmm%d, %ld(%%rbp)", fp, s->offset);
        } else {
            emit_line("movq %s, %%rax", arg64[gp]);
            sprintf(m, "%ld(%%rbp)", s->offset);
            store(t, m);
        }
    }
    named_gp = st.gp;
    named_fp = st.fp;
    named_stack = st.stack;
}

static void simple_function(Func *f)
{
    int i, skip;
    Sym *s;

    s = f->sym;
    depth = 0;
    ret_label = new_label();
    f->frame = (f->frame + 15) / 16 * 16;
    if (returns_in_memory(s->type->base)) {
        f->frame += 16;
        hidden_ret = -f->frame;
    }
    if (s->type->variadic) {
        f->frame += 176;
        save_area = -f->frame;
    }
    function_header(s);
    emit_line("pushq %%rbp");
    emit_line("movq %%rsp, %%rbp");
    if (f->frame)
        emit_line("subq $%ld, %%rsp", f->frame);
    if (s->type->variadic) {
        for (i = 0; i < 6; i++)
            emit_line("movq %s, %ld(%%rbp)", arg64[i], save_area + i * 8);
        skip = new_label();
        emit_line("testb %%al, %%al");
        emit_line("je .L%d", skip);
        for (i = 0; i < 8; i++)
            emit_line("movups %%xmm%d, %ld(%%rbp)", i, save_area + 48 + i * 16);
        emit_label(skip);
    }
    spill_params(f);
    gen_stmt(f->body);
    if (strcmp(s->label, "main") == 0)
        emit_line("xorl %%eax, %%eax");
    emit_label(ret_label);
    emit_line("leave");
    emit_line("ret");
    function_end(s);
}

void function_header(Sym *s)
{
    emit("\t.text\n");
    if (!s->is_static)
        emit("\t.globl %s\n", s->label);
    emit("\t.type %s, @function\n%s:\n", s->label, s->label);
}

void function_end(Sym *s)
{
    emit("\t.size %s, .-%s\n", s->label, s->label);
}

void gen_function(Func *f)
{
    FnText *t;

    t = xalloc(sizeof *t);
    t->sym = f->sym;
    *functions_end = t;
    functions_end = &t->next;
    cur_text = t;
    out = &t->text;
    if (!opt_level || !compile_function(f))
        simple_function(f);
    cur_text = NULL;
    out = unit;
}

/* Output the functions that are global or that something needs. */
static void put_functions(void)
{
    FnText *f;
    int k, again;

    do {
        again = 0;
        for (f = functions; f; f = f->next) {
            if (f->sym->is_static && !f->sym->needed)
                continue;
            for (k = 0; k < f->nneeds; k++)
                if (!f->needs[k]->needed) {
                    f->needs[k]->needed = 1;
                    again = 1;
                }
            f->nneeds = 0;
        }
    } while (again);
    for (f = functions; f; f = f->next) {
        if (!f->sym->is_static || f->sym->needed || !opt_level)
            buf_put(out, f->text.p, f->text.len);
        free(f->text.p);
    }
}

/* ---- data ---- */

static int by_offset(const void *a, const void *b)
{
    const Reloc *p, *q;

    p = *(const Reloc *const *)a;
    q = *(const Reloc *const *)b;
    return p->offset < q->offset ? -1 : p->offset > q->offset;
}

static void put_bytes(const char *p, long n)
{
    long i, run;

    for (i = 0; i < n;) {
        for (run = 0; i + run < n && p[i + run] == 0; run++)
            ;
        if (run >= 8 || (run > 0 && i + run == n)) {
            emit_line(".zero %ld", run);
            i += run;
            continue;
        }
        emit("\t.byte ");
        for (run = 0; i < n && run < 16; run++, i++) {
            if (run && i + 8 <= n && memcmp(p + i, "\0\0\0\0\0\0\0", 8) == 0)
                break;
            emit(run ? ",%d" : "%d", (unsigned char)p[i]);
        }
        buf_putc(out, '\n');
    }
}

static void gen_object(Sym *s)
{
    Data *d;
    Reloc *r, **v;
    long size, pos;
    int n, i, align;
    const Type *t;

    size = type_size(s->type);
    align = type_align(s->type);
    if (size >= 16 && align < 16)
        align = 16;
    d = s->data;
    for (t = s->type; t->kind == T_ARRAY; t = t->base)
        ;
    if (!d)
        emit_line(".bss");
    else if (s->is_string || (t->quals & (Q_CONST | Q_VOLATILE)) == Q_CONST)
        emit_line(".section .rodata");
    else
        emit_line(".data");
    if (!s->is_static)
        emit_line(".globl %s", s->label);
    emit_line(".align %d", align);
    emit_line(".type %s, @object", s->label);
    emit_line(".size %s, %ld", s->label, size);
    emit("%s:\n", s->label);
    pos = 0;
    if (d) {
        n = 0;
        for (r = d->relocs; r; r = r->next)
            n++;
        v = xalloc((size_t)(n + 1) * sizeof *v);
        for (i = 0, r = d->relocs; r; r = r->next)
            v[i++] = r;
        qsort(v, (size_t)n, sizeof *v, by_offset);
        for (i = 0; i < n; i++) {
            put_bytes(d->p + pos, v[i]->offset - pos);
            mention(v[i]->sym);
            emit_line(".quad %s%+ld", v[i]->sym->label, v[i]->addend);
            pos = v[i]->offset + 8;
        }
        put_bytes(d->p + pos, d->len - pos);
        pos = d->len;
    }
    if (size > pos)
        emit_line(".zero %ld", size - pos);
}

void gen_begin(Buf *b)
{
    unit = out = b;
    functions = NULL;
    functions_end = &functions;
}

void gen_end(void)
{
    Sym *s;

    for (s = statics; s; s = s->next) {
        if (s->type->kind == T_FUNC || (!s->defined && !s->tentative))
            continue;
        if (s->is_static && !s->referenced)
            continue;
        gen_object(s);
    }
    generate_literals();
    put_functions();
    emit_line(".section .note.GNU-stack,\"\",@progbits");
}
