/* type.c - type representation, compatibility and layout queries */
#include <stdlib.h>
#include <string.h>
#include "cc.h"

#define BASIC(kind) {kind, 0, NULL, 0, NULL, 0, 0, 0, NULL, NULL}
static Type basic[T_LDOUBLE + 1] = {
    BASIC(T_VOID), BASIC(T_CHAR), BASIC(T_SCHAR), BASIC(T_UCHAR),
    BASIC(T_SHORT), BASIC(T_USHORT), BASIC(T_INT), BASIC(T_UINT),
    BASIC(T_LONG), BASIC(T_ULONG), BASIC(T_FLOAT), BASIC(T_DOUBLE),
    BASIC(T_LDOUBLE)
};

Type *ty_basic[T_LDOUBLE + 1] = {
    &basic[T_VOID], &basic[T_CHAR], &basic[T_SCHAR], &basic[T_UCHAR],
    &basic[T_SHORT], &basic[T_USHORT], &basic[T_INT], &basic[T_UINT],
    &basic[T_LONG], &basic[T_ULONG], &basic[T_FLOAT], &basic[T_DOUBLE],
    &basic[T_LDOUBLE]
};
Type *ty_void = &basic[T_VOID];
Type *ty_char = &basic[T_CHAR];
Type *ty_int = &basic[T_INT];
Type *ty_uint = &basic[T_UINT];
Type *ty_long = &basic[T_LONG];
Type *ty_ulong = &basic[T_ULONG];
Type *ty_float = &basic[T_FLOAT];
Type *ty_double = &basic[T_DOUBLE];
Type *ty_ldouble = &basic[T_LDOUBLE];
Type *ty_wchar = &basic[T_INT];

Type *new_type(int kind, Type *base)
{
    Type *t;

    t = xalloc(sizeof *t);
    t->kind = kind;
    t->base = base;
    return t;
}

Type *ptr_to(Type *t)
{
    return new_type(T_PTR, t);
}

Type *array_of(Type *t, long len)
{
    Type *a;

    a = new_type(T_ARRAY, t);
    a->len = len;
    return a;
}

/* Add qualifiers.  Qualifying an array qualifies its elements. */
Type *qualified(Type *t, int quals)
{
    Type *n;

    if ((t->quals | quals) == t->quals && t->kind != T_ARRAY)
        return t;
    if (quals == 0)
        return t;
    n = xalloc(sizeof *n);
    *n = *t;
    if (t->kind == T_ARRAY)
        n->base = qualified(t->base, quals);
    else
        n->quals |= quals;
    return n;
}

Type *unqual(Type *t)
{
    Type *n;

    if (!t->quals)
        return t;
    if (t->kind <= T_LDOUBLE)
        return ty_basic[t->kind];
    n = xalloc(sizeof *n);
    *n = *t;
    n->quals = 0;
    return n;
}

long type_size(const Type *t)
{
    static const char sizes[] = {1, 1, 1, 1, 2, 2, 4, 4, 8, 8, 4, 8, 16, 8};

    switch (t->kind) {
    case T_ARRAY: return t->len < 0 ? 0 : t->len * type_size(t->base);
    case T_FUNC: return 1;
    case T_STRUCT:
    case T_UNION: return t->rec->size;
    }
    return sizes[t->kind];
}

int type_align(const Type *t)
{
    if (t->kind == T_ARRAY)
        return type_align(t->base);
    if (is_record(t))
        return t->rec->complete ? t->rec->align : 1;
    return (int)type_size(t);
}

int is_integer(const Type *t)
{
    return t->kind >= T_CHAR && t->kind <= T_ULONG;
}

int is_unsigned(const Type *t)
{
    return t->kind == T_UCHAR || t->kind == T_USHORT || t->kind == T_UINT
        || t->kind == T_ULONG || t->kind == T_PTR;
}

int is_floating(const Type *t)
{
    return t->kind >= T_FLOAT && t->kind <= T_LDOUBLE;
}

int is_arith(const Type *t)
{
    return t->kind >= T_CHAR && t->kind <= T_LDOUBLE;
}

int is_scalar(const Type *t)
{
    return t->kind >= T_CHAR && t->kind <= T_PTR;
}

int is_record(const Type *t)
{
    return t->kind == T_STRUCT || t->kind == T_UNION;
}

int is_complete(const Type *t)
{
    if (t->kind == T_VOID)
        return 0;
    if (t->kind == T_ARRAY)
        return t->len >= 0 && is_complete(t->base);
    if (is_record(t))
        return t->rec->complete;
    return 1;
}

Type *promoted(Type *t)
{
    if (t->kind >= T_CHAR && t->kind <= T_USHORT)
        return ty_int;
    return unqual(t);
}

Type *arg_promoted(Type *t)
{
    return t->kind == T_FLOAT ? ty_double : promoted(t);
}

/* Can a prototype agree with an old-style declaration? */
static int old_style_ok(Type *proto, Type *old)
{
    Param *p, *q;

    if (proto->variadic)
        return 0;
    q = old->params;
    for (p = proto->params; p; p = p->next) {
        if (old->olddef) {
            if (!q || !compatible(unqual(p->type),
                                  arg_promoted(q->type)))
                return 0;
            q = q->next;
        } else if (!compatible(unqual(p->type), arg_promoted(p->type))) {
            return 0;
        }
    }
    return !old->olddef || !q;
}

int compatible(Type *a, Type *b)
{
    Param *p, *q;

    if (a == b)
        return 1;
    if (a->kind != b->kind || a->quals != b->quals)
        return 0;
    switch (a->kind) {
    case T_PTR:
        return compatible(a->base, b->base);
    case T_ARRAY:
        return (a->len < 0 || b->len < 0 || a->len == b->len)
            && compatible(a->base, b->base);
    case T_STRUCT:
    case T_UNION:
        return a->rec == b->rec;
    case T_FUNC:
        if (!compatible(unqual(a->base), unqual(b->base)))
            return 0;
        if (a->oldstyle && b->oldstyle)
            return 1;
        if (a->oldstyle)
            return old_style_ok(b, a);
        if (b->oldstyle)
            return old_style_ok(a, b);
        if (a->variadic != b->variadic)
            return 0;
        for (p = a->params, q = b->params; p && q; p = p->next, q = q->next)
            if (!compatible(unqual(p->type), unqual(q->type)))
                return 0;
        return !p && !q;
    }
    return 1;
}

/* a and b must be compatible. */
Type *composite(Type *a, Type *b)
{
    Type *t;
    Param *p, *q, *n, **end;

    if (a == b)
        return a;
    if (a->kind == T_PTR || a->kind == T_ARRAY) {
        t = new_type(a->kind, composite(a->base, b->base));
        t->quals = a->quals;
        t->len = a->len >= 0 ? a->len : b->len;
        return t;
    }
    if (a->kind != T_FUNC)
        return a;
    if (a->oldstyle != b->oldstyle)
        return a->oldstyle ? b : a;
    if (a->oldstyle)
        return a->olddef ? a : b;
    t = xalloc(sizeof *t);
    *t = *a;
    t->base = composite(a->base, b->base);
    end = &t->params;
    for (p = a->params, q = b->params; p && q; p = p->next, q = q->next) {
        n = xalloc(sizeof *n);
        *n = *p;
        n->type = compatible(p->type, q->type)
            ? composite(p->type, q->type) : p->type;
        *end = n;
        end = &n->next;
    }
    *end = NULL;
    return t;
}

/* ---- names for diagnostics ---- */

static void name_type(Type *t, Buf *b)
{
    static const char *const names[] = {
        "void", "char", "signed char", "unsigned char", "short",
        "unsigned short", "int", "unsigned int", "long", "unsigned long",
        "float", "double", "long double"
    };
    char num[32];
    Param *p;

    if (t->quals && t->kind != T_PTR) {
        if (t->quals & Q_CONST)
            buf_puts(b, "const ");
        if (t->quals & Q_VOLATILE)
            buf_puts(b, "volatile ");
    }
    switch (t->kind) {
    case T_PTR:
        if (t->base->kind == T_FUNC || t->base->kind == T_ARRAY) {
            buf_puts(b, "pointer to ");
            name_type(t->base, b);
            break;
        }
        name_type(t->base, b);
        buf_puts(b, t->base->kind == T_PTR ? "*" : " *");
        if (t->quals & Q_CONST)
            buf_puts(b, "const");
        if (t->quals & Q_VOLATILE)
            buf_puts(b, "volatile");
        break;
    case T_ARRAY:
        name_type(t->base, b);
        if (t->len >= 0) {
            sprintf(num, "[%ld]", t->len);
            buf_puts(b, num);
        } else {
            buf_puts(b, "[]");
        }
        break;
    case T_FUNC:
        name_type(t->base, b);
        buf_puts(b, "(");
        if (!t->oldstyle) {
            if (!t->params)
                buf_puts(b, "void");
            for (p = t->params; p; p = p->next) {
                name_type(p->type, b);
                if (p->next || t->variadic)
                    buf_puts(b, ", ");
            }
            if (t->variadic)
                buf_puts(b, "...");
        }
        buf_puts(b, ")");
        break;
    case T_STRUCT:
    case T_UNION:
        buf_puts(b, t->kind == T_STRUCT ? "struct " : "union ");
        buf_puts(b, t->rec->tag ? t->rec->tag->s : "<unnamed>");
        break;
    default:
        buf_puts(b, names[t->kind]);
    }
}

const char *type_name(Type *t)
{
    Buf b;

    memset(&b, 0, sizeof b);
    name_type(t, &b);
    return b.p;
}
