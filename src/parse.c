/* parse.c - scopes, declarations, initializers and statements */
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include "cc.h"

typedef struct Spec {
    Type *type;
    int storage;              /* K_TYPEDEF, K_EXTERN, ... or 0 */
    int empty;                /* no specifiers at all */
    int has_tag;              /* struct, union or enum specifier */
    Token *tok;
} Spec;

typedef struct Label {
    Name *name;
    int label;
    int defined;
    Token *tok;
    struct Label *next;
} Label;

Sym *statics;
static Sym **statics_end;
static Binding *scope;        /* bindings of the innermost scope */
static Binding *scopes[1024];
static int depth;
static int label_count;
static int static_count;

static Label *labels;         /* of the current function */
static int brk_label, cont_label;
static Node *cur_switch;

static Type *declarator(Type *base, Token **name);
static Type *checked_declarator(Type *base, Token **name);
static void local_declaration(Node ***end);
static Node *statement(void);
static Node *compound(void);
static void declspecs(Spec *sp);

/* ---- tokens ---- */

int accept(int id)
{
    if (tok->id != id)
        return 0;
    tok = tok->next;
    return 1;
}

static const char *spelling(int id)
{
    switch (id) {
    case P_LPAREN: return "(";
    case P_RPAREN: return ")";
    case P_LBRACE: return "{";
    case P_RBRACE: return "}";
    case P_RBRACK: return "]";
    case P_COLON: return ":";
    case P_SEMI: return ";";
    case P_COMMA: return ",";
    case K_WHILE: return "while";
    }
    return "?";
}

Token *expect(int id)
{
    Token *t;

    t = tok;
    if (t->id != id)
        fatal_at(t, "expected '%s' before '%s'", spelling(id),
                 t->kind == TK_EOF ? "end of file" : t->name->s);
    tok = t->next;
    return t;
}

int new_label(void)
{
    return ++label_count;
}

/* ---- scopes ---- */

static void enter(void)
{
    if (depth + 1 >= (int)(sizeof scopes / sizeof scopes[0]))
        fatal_at(tok, "blocks nested too deeply");
    scopes[depth++] = scope;
    scope = NULL;
}

/* Returns the bindings that went out of scope. */
static Binding *leave(void)
{
    Binding *b, *old;

    old = scope;
    for (b = scope; b; b = b->next)
        if (b->is_tag)
            b->name->tag = b->outer;
        else
            b->name->ident = b->outer;
    scope = scopes[--depth];
    return old;
}

static Binding *bind(Name *name, int is_tag)
{
    Binding *b;

    b = xalloc(sizeof *b);
    b->name = name;
    b->is_tag = is_tag;
    b->depth = depth;
    b->outer = is_tag ? name->tag : name->ident;
    b->next = scope;
    scope = b;
    if (is_tag)
        name->tag = b;
    else
        name->ident = b;
    return b;
}

Sym *lookup(Name *n)
{
    return n->ident ? n->ident->sym : NULL;
}

static Sym *local_lookup(Name *n)
{
    return n->ident && n->ident->depth == depth ? n->ident->sym : NULL;
}

static Sym *new_sym(int kind, Name *name, Type *type, Token *t)
{
    Sym *s;

    s = xalloc(sizeof *s);
    s->kind = kind;
    s->name = name;
    s->type = type;
    s->tok = t;
    return s;
}

/* Declare a name without linkage in the current scope. */
static Sym *declare(int kind, Token *name, Type *type)
{
    Sym *s;

    if (local_lookup(name->name))
        error_at(name, "redeclaration of '%s'", name->name->s);
    s = new_sym(kind, name->name, type, name);
    bind(name->name, 0)->sym = s;
    return s;
}

static void add_static(Sym *s)
{
    *statics_end = s;
    statics_end = &s->next;
}

Sym *new_static(Type *type, const char *stem)
{
    Sym *s;
    char *label;

    s = new_sym(S_VAR, NULL, type, tok);
    label = xalloc(strlen(stem) + 24);
    sprintf(label, "%s.%d", stem, ++static_count);
    s->label = label;
    s->is_static = 1;
    add_static(s);
    return s;
}

static void allocate(Sym *s)
{
    long align, size;

    align = type_align(s->type);
    size = type_size(s->type);
    if (size >= 16 && align < 16)
        align = 16;
    if (is_record(s->type)) {         /* moved from registers whole */
        size = (size + 7) / 8 * 8;
        if (align < 8)
            align = 8;
    }
    s->is_local = 1;
    cur_func->frame = (cur_func->frame + size + align - 1) / align * align;
    if (cur_func->frame > 0x7fff0000L)
        fatal_at(s->tok, "stack frame too large");
    s->offset = -cur_func->frame;
}

Sym *new_temp(Type *type)
{
    Sym *s;

    s = new_sym(S_VAR, NULL, type, tok);
    if (cur_func)
        allocate(s);
    else
        s->is_local = 1;      /* only reachable from invalid initializers */
    return s;
}

/* Declare or redeclare a function or object with linkage. */
static Sym *declare_linked(Token *name, Type *type, int storage)
{
    Sym *s, *here;
    Name *n;

    n = name->name;
    here = local_lookup(n);
    s = n->linked;
    if (here && here != s) {
        error_at(name, "redeclaration of '%s'", n->s);
        return here;
    }
    if (!s) {
        s = new_sym(type->kind == T_FUNC ? S_FUNC : S_VAR, n, type, name);
        s->label = n->s;
        s->has_linkage = 1;
        s->is_static = storage == K_STATIC;
        n->linked = s;
        add_static(s);
    } else {
        if (!compatible(s->type, type))
            error_at(name, "conflicting types for '%s' ('%s' and '%s')",
                     n->s, type_name(s->type), type_name(type));
        else
            s->type = composite(s->type, type);
        if ((storage == K_STATIC && !s->is_static)
            || (storage == 0 && s->is_static && s->kind == S_VAR))
            error_at(name, "conflicting linkage for '%s'", n->s);
    }
    if (!here)
        bind(n, 0)->sym = s;
    return s;
}

Sym *implicit_function(Token *t)
{
    Type *ty;

    ty = new_type(T_FUNC, ty_int);
    ty->oldstyle = 1;
    return declare_linked(t, ty, K_EXTERN);
}

/* ---- struct, union, enum ---- */

static void finish_layout(Record *r, long bits)
{
    long a;

    a = r->align;
    r->size = ((bits + 7) / 8 + a - 1) / a * a;
    r->complete = 1;
}

static void members(Type *ty)
{
    Record *r;
    Member *m, *o, **end;
    Spec sp;
    Token *name, *t;
    Type *mt;
    long pos, max, align, width;

    r = ty->rec;
    r->align = 1;
    end = &r->members;
    pos = max = 0;
    if (tok->id == P_RBRACE)
        error_at(tok, "empty %s", ty->kind == T_STRUCT ? "struct" : "union");
    while (!accept(P_RBRACE)) {
        t = tok;
        if (!is_typename(t))
            fatal_at(t, "expected a member declaration before '%s'",
                     t->kind == TK_EOF ? "end of file" : t->name->s);
        declspecs(&sp);
        if (sp.storage)
            error_at(t, "storage class in a member declaration");
        if (tok->id == P_SEMI)
            error_at(t, "member declaration declares nothing");
        while (tok->id != P_SEMI) {
            name = NULL;
            mt = sp.type;
            t = tok;
            if (tok->id != P_COLON) {
                mt = checked_declarator(sp.type, &name);
                if (!name)
                    fatal_at(t, "expected a member name");
                if (mt->kind == T_FUNC || !is_complete(mt)) {
                    error_at(name, "member '%s' has invalid type '%s'",
                             name->name->s, type_name(mt));
                    mt = ty_int;
                }
                for (o = r->members; o; o = o->next)
                    if (o->name == name->name)
                        error_at(name, "duplicate member '%s'",
                                 name->name->s);
            }
            m = xalloc(sizeof *m);
            m->name = name ? name->name : NULL;
            m->type = mt;
            if ((mt->quals & Q_CONST)
                || (is_record(mt) && mt->rec->has_const))
                r->has_const = 1;
            if (mt->kind == T_ARRAY) {
                Type *e;

                for (e = mt; e->kind == T_ARRAY; e = e->base)
                    ;
                if ((e->quals & Q_CONST)
                    || (is_record(e) && e->rec->has_const))
                    r->has_const = 1;
            }
            if (ty->kind == T_UNION)
                pos = 0;
            if (accept(P_COLON)) {
                width = const_int("bit-field width");
                if (mt->kind != T_INT && mt->kind != T_UINT) {
                    error_at(t, "bit-field has type '%s'", type_name(mt));
                    m->type = ty_int;
                }
                if (width < 0 || width > 32 || (width == 0 && name)) {
                    error_at(t, "invalid bit-field width %ld", width);
                    width = 1;
                }
                if (width == 0 || pos % 32 + width > 32)
                    pos = (pos + 31) / 32 * 32;
                m->is_bits = 1;
                m->bit_width = (int)width;
                m->bit_off = (int)(pos % 32);
                m->offset = pos / 32 * 4;
                pos += width;
                align = name ? 4 : 1;
            } else {
                align = type_align(mt);
                pos = (pos + 7) / 8;
                pos = (pos + align - 1) / align * align;
                m->offset = pos;
                pos = (pos + type_size(mt)) * 8;
            }
            if (align > r->align)
                r->align = (int)align;
            if (pos > max)
                max = pos;
            *end = m;
            end = &m->next;
            if (!accept(P_COMMA))
                break;
            if (tok->id == P_SEMI)
                fatal_at(tok, "expected a member name before ';'");
        }
        expect(P_SEMI);
    }
    finish_layout(r, max);
}

static Type *record_spec(void)
{
    int kind;
    Token *tag;
    Binding *b;
    Type *ty;

    kind = tok->id;
    tok = tok->next;
    tag = NULL;
    if (tok->kind == TK_IDENT && tok->id == 0) {
        tag = tok;
        tok = tok->next;
    } else if (tok->id != P_LBRACE) {
        fatal_at(tok, "expected a tag or '{' before '%s'",
                 tok->kind == TK_EOF ? "end of file" : tok->name->s);
    }
    b = tag ? tag->name->tag : NULL;
    if (b && (tok->id == P_LBRACE || tok->id == P_SEMI)
        && b->depth != depth)
        b = NULL;
    if (b && b->tag_kind != kind) {
        error_at(tag, "'%s' is a different kind of tag", tag->name->s);
        b = NULL;
    }
    if (b) {
        ty = b->tag_type;
    } else {
        ty = new_type(kind == K_STRUCT ? T_STRUCT : T_UNION, NULL);
        ty->rec = xalloc(sizeof *ty->rec);
        if (tag) {
            ty->rec->tag = tag->name;
            b = bind(tag->name, 1);
            b->tag_kind = kind;
            b->tag_type = ty;
        }
    }
    if (tok->id == P_LBRACE) {
        if (ty->rec->complete || ty->rec->members) {
            error_at(tag, "redefinition of '%s'", type_name(ty));
            ty = new_type(ty->kind, NULL);
            ty->rec = xalloc(sizeof *ty->rec);
        }
        tok = tok->next;
        members(ty);
    }
    return ty;
}

static void enumerators(void)
{
    Token *name;
    long v;
    int over;

    v = 0;
    over = 0;
    do {
        name = tok;
        if (name->id == P_RBRACE && name->next)
            fatal_at(name, "expected an enumerator before '}'");
        if (name->kind != TK_IDENT || name->id)
            fatal_at(name, "expected an enumerator before '%s'",
                     name->name->s);
        tok = tok->next;
        if (accept(P_ASSIGN)) {
            Token *t;

            t = tok;
            v = const_int("enumerator value");
            over = 0;
            if (v > INT_MAX || v < INT_MIN)
                error_at(t, "enumerator value is not in the range of int");
        } else if (over) {
            error_at(name, "enumerator value is not in the range of int");
        }
        declare(S_ENUMCONST, name, ty_int)->value = v;
        if (v == INT_MAX)
            over = 1;
        v++;
    } while (accept(P_COMMA));
    expect(P_RBRACE);
}

static Type *enum_spec(void)
{
    Token *tag;
    Binding *b;

    tok = tok->next;
    tag = NULL;
    if (tok->kind == TK_IDENT && tok->id == 0) {
        tag = tok;
        tok = tok->next;
    }
    if (tok->id == P_LBRACE) {
        tok = tok->next;
        if (tag) {
            b = tag->name->tag;
            if (b && b->depth == depth)
                error_at(tag, "redefinition of tag '%s'", tag->name->s);
            b = bind(tag->name, 1);
            b->tag_kind = K_ENUM;
            b->tag_type = ty_int;
        }
        enumerators();
    } else if (!tag) {
        fatal_at(tok, "expected a tag or '{' after 'enum'");
    } else {
        b = tag->name->tag;
        if (!b)
            error_at(tag, "'enum %s' is not defined", tag->name->s);
        else if (b->tag_kind != K_ENUM)
            error_at(tag, "'%s' is a different kind of tag", tag->name->s);
    }
    return ty_int;
}

/* ---- specifiers and declarators ---- */

/* Can t start declaration specifiers? */
int is_typename(const Token *t)
{
    Sym *s;

    switch (t->id) {
    case K_AUTO: case K_CHAR: case K_CONST: case K_DOUBLE: case K_ENUM:
    case K_EXTERN: case K_FLOAT: case K_INT: case K_LONG: case K_REGISTER:
    case K_SHORT: case K_SIGNED: case K_STATIC: case K_STRUCT:
    case K_TYPEDEF: case K_UNION: case K_UNSIGNED: case K_VOID:
    case K_VOLATILE:
        return 1;
    }
    if (t->kind != TK_IDENT || t->id)
        return 0;
    s = lookup(t->name);
    return s && s->kind == S_TYPEDEF;
}

static void declspecs(Spec *sp)
{
    enum { VOID = 1, CHAR = 2, SHORT = 4, INT = 8, LONG = 16, FLOAT = 32,
           DOUBLE = 64, SIGNED = 128, UNSIGNED = 256, OTHER = 512 };
    int bits, bit, quals, q, kind;
    Token *t;
    Type *other;

    bits = quals = 0;
    other = NULL;
    memset(sp, 0, sizeof *sp);
    sp->tok = tok;
    for (;;) {
        t = tok;
        bit = 0;
        switch (t->id) {
        case K_TYPEDEF: case K_EXTERN: case K_STATIC: case K_AUTO:
        case K_REGISTER:
            if (sp->storage)
                error_at(t, "more than one storage class");
            sp->storage = t->id;
            tok = t->next;
            continue;
        case K_CONST:
        case K_VOLATILE:
            q = t->id == K_CONST ? Q_CONST : Q_VOLATILE;
            if (quals & q)
                error_at(t, "duplicate '%s'", t->name->s);
            quals |= q;
            tok = t->next;
            continue;
        case K_VOID: bit = VOID; break;
        case K_CHAR: bit = CHAR; break;
        case K_SHORT: bit = SHORT; break;
        case K_INT: bit = INT; break;
        case K_LONG: bit = LONG; break;
        case K_FLOAT: bit = FLOAT; break;
        case K_DOUBLE: bit = DOUBLE; break;
        case K_SIGNED: bit = SIGNED; break;
        case K_UNSIGNED: bit = UNSIGNED; break;
        case K_STRUCT:
        case K_UNION:
        case K_ENUM:
            if (bits)
                error_at(t, "invalid combination of type specifiers");
            bits |= OTHER;
            sp->has_tag = 1;
            other = t->id == K_ENUM ? enum_spec() : record_spec();
            continue;
        }
        if (bit) {
            if (bit == LONG && (bits & LONG))
                error_at(t, "'long long' is not C89");
            else if (bits & bit)
                error_at(t, "duplicate '%s'", t->name->s);
            bits |= bit;
            tok = t->next;
            continue;
        }
        if (!bits && is_typename(t)) {
            other = lookup(t->name)->type;
            if (other->quals & quals)
                error_at(t, "duplicate type qualifier");
            bits |= OTHER;
            tok = t->next;
            continue;
        }
        break;
    }
    sp->empty = sp->tok == tok;
    switch (bits) {
    case OTHER: kind = -1; break;
    case VOID: kind = T_VOID; break;
    case CHAR: kind = T_CHAR; break;
    case SIGNED | CHAR: kind = T_SCHAR; break;
    case UNSIGNED | CHAR: kind = T_UCHAR; break;
    case SHORT: case SIGNED | SHORT: case SHORT | INT:
    case SIGNED | SHORT | INT: kind = T_SHORT; break;
    case UNSIGNED | SHORT: case UNSIGNED | SHORT | INT:
        kind = T_USHORT; break;
    case 0: case INT: case SIGNED: case SIGNED | INT: kind = T_INT; break;
    case UNSIGNED: case UNSIGNED | INT: kind = T_UINT; break;
    case LONG: case SIGNED | LONG: case LONG | INT:
    case SIGNED | LONG | INT: kind = T_LONG; break;
    case UNSIGNED | LONG: case UNSIGNED | LONG | INT:
        kind = T_ULONG; break;
    case FLOAT: kind = T_FLOAT; break;
    case DOUBLE: kind = T_DOUBLE; break;
    case LONG | DOUBLE: kind = T_LDOUBLE; break;
    default:
        error_at(sp->tok, "invalid combination of type specifiers");
        kind = T_INT;
    }
    if (kind >= 0)
        other = ty_basic[kind];
    if (other->kind == T_ARRAY && (quals & Q_CONST)) {
        Type *e;

        for (e = other; e->kind == T_ARRAY; e = e->base)
            ;
        if (e->quals & quals)
            error_at(sp->tok, "duplicate type qualifier");
    }
    sp->type = qualified(other, quals);
}

static Type *parameters(Type *ret)
{
    Type *ft, *ty;
    Param *p, **end;
    Spec sp;
    Token *name, *t;

    ft = new_type(T_FUNC, ret);
    end = &ft->params;
    if (accept(P_RPAREN)) {
        ft->oldstyle = 1;
        return ft;
    }
    if (tok->kind == TK_IDENT && !tok->id && !is_typename(tok)) {
        ft->oldstyle = 1;
        do {
            if (tok->kind != TK_IDENT || tok->id || is_typename(tok))
                fatal_at(tok, "expected a parameter name before '%s'",
                         tok->name->s);
            p = xalloc(sizeof *p);
            p->name = tok->name;
            p->tok = tok;
            *end = p;
            end = &p->next;
            tok = tok->next;
        } while (accept(P_COMMA));
        expect(P_RPAREN);
        return ft;
    }
    enter();
    do {
        if (tok->id == P_ELLIPSIS && ft->params) {
            tok = tok->next;
            ft->variadic = 1;
            break;
        }
        t = tok;
        if (!is_typename(t))
            fatal_at(t, "expected a parameter declaration before '%s'",
                     t->kind == TK_EOF ? "end of file" : t->name->s);
        declspecs(&sp);
        if (sp.storage && sp.storage != K_REGISTER)
            error_at(t, "invalid storage class for a parameter");
        name = NULL;
        ty = checked_declarator(sp.type, &name);
        if (ty->kind == T_VOID && !name && !ft->params
            && tok->id == P_RPAREN) {
            if (ty->quals || sp.storage)
                error_at(t, "'void' parameter must not be qualified");
            break;
        }
        if (ty->kind == T_VOID) {
            error_at(t, "parameter has type 'void'");
            ty = ty_int;
        }
        if (ty->kind == T_ARRAY)
            ty = ptr_to(ty->base);
        else if (ty->kind == T_FUNC)
            ty = ptr_to(ty);
        p = xalloc(sizeof *p);
        p->type = ty;
        p->tok = name ? name : t;
        p->is_register = sp.storage == K_REGISTER;
        if (name) {
            p->name = name->name;
            declare(S_VAR, name, ty)->is_local = 1;
        }
        *end = p;
        end = &p->next;
    } while (accept(P_COMMA));
    ft->scope = leave();
    expect(P_RPAREN);
    return ft;
}

static Type *suffixes(Type *base)
{
    long len;
    Token *t;

    t = tok;
    if (accept(P_LPAREN)) {
        base = parameters(base);
        base->base = suffixes(base->base);
        return base;
    }
    if (accept(P_LBRACK)) {
        len = -1;
        if (tok->id != P_RBRACK) {
            len = const_int("array size");
            if (len <= 0) {
                error_at(t, "array size must be positive");
                len = 1;
            }
        }
        expect(P_RBRACK);
        base = suffixes(base);
        if (len > 0 && type_size(base) > 0
            && len > 0x7fffffffffffL / type_size(base)) {
            error_at(t, "array is too large");
            len = 1;
        }
        return array_of(base, len);
    }
    return base;
}

/* Parses a declarator, abstract or not; *name stays NULL if abstract. */
static Type *declarator(Type *base, Token **name)
{
    Token *inside, *after;
    int quals, q, nest;

    while (accept(P_STAR)) {
        base = ptr_to(base);
        quals = 0;
        while (tok->id == K_CONST || tok->id == K_VOLATILE) {
            q = tok->id == K_CONST ? Q_CONST : Q_VOLATILE;
            if (quals & q)
                error_at(tok, "duplicate '%s'", tok->name->s);
            quals |= q;
            tok = tok->next;
        }
        base = qualified(base, quals);
    }
    if (tok->id == P_LPAREN && tok->next->id != P_RPAREN
        && !is_typename(tok->next)) {
        /* the suffixes apply first, so parse them before the inside */
        inside = tok->next;
        for (nest = 0;; tok = tok->next) {
            if (tok->kind == TK_EOF)
                fatal_at(inside, "missing ')' in a declarator");
            if (tok->id == P_LPAREN)
                nest++;
            else if (tok->id == P_RPAREN && --nest == 0)
                break;
        }
        tok = tok->next;
        base = suffixes(base);
        after = tok;
        tok = inside;
        base = declarator(base, name);
        expect(P_RPAREN);
        tok = after;
        return base;
    }
    if (tok->kind == TK_IDENT && !tok->id) {
        *name = tok;
        tok = tok->next;
    }
    return suffixes(base);
}

static Type *checked_declarator(Type *base, Token **name)
{
    Type *ty, *t;
    Token *at;

    at = tok;
    ty = declarator(base, name);
    for (t = ty; t->base; t = t->base) {
        if (t->kind == T_ARRAY
            && (t->base->kind == T_FUNC || !is_complete(t->base))) {
            error_at(at, "array of elements of type '%s'",
                     type_name(t->base));
            return ptr_to(ty_int);
        }
        if (t->kind == T_FUNC
            && (t->base->kind == T_FUNC || t->base->kind == T_ARRAY)) {
            error_at(at, "function returning type '%s'",
                     type_name(t->base));
            return ptr_to(ty_int);
        }
        if (t->kind == T_ARRAY && t->len > 0
            && type_size(t->base) > 0x7fffffffffffL / t->len) {
            error_at(at, "array is too large");
            return ptr_to(ty_int);
        }
    }
    return ty;
}

/* type-name, as in casts and sizeof */
Type *type_name_decl(void)
{
    Spec sp;
    Token *name, *t;
    Type *ty;

    t = tok;
    if (!is_typename(t))
        fatal_at(t, "expected a type name before '%s'",
                 t->kind == TK_EOF ? "end of file" : t->name->s);
    declspecs(&sp);
    if (sp.storage)
        error_at(t, "storage class in a type name");
    name = NULL;
    ty = checked_declarator(sp.type, &name);
    if (name)
        error_at(name, "unexpected '%s' in a type name", name->name->s);
    return ty;
}

/* ---- initializers ---- */

/* Write n bytes at off, growing the object with zeros. */
void data_put(Data *d, long off, const char *p, long n)
{
    char *np;
    long cap;

    if (off + n > d->cap) {
        cap = (off + n) * 2;
        np = xalloc((size_t)cap);
        if (d->len)
            memcpy(np, d->p, (size_t)d->len);
        d->p = np;
        d->cap = cap;
    }
    memcpy(d->p + off, p, (size_t)n);
    if (off + n > d->len)
        d->len = off + n;
}

static void put_scalar(Data *d, long off, Type *ty, Member *m, Node *n)
{
    char b[16];
    float f;
    double g;
    unsigned long v, mask;
    int i, size;
    Reloc *r;
    Sym *s;
    long add;

    memset(b, 0, sizeof b);
    size = (int)type_size(ty);
    if (n->kind == N_NUM) {
        check_overflow(n);
        v = (unsigned long)n->num;
        if (m && m->is_bits) {
            mask = (1UL << m->bit_width) - 1;
            v = (v & mask) << m->bit_off;
            if (off < d->len)
                for (i = 0; i < 4 && off + i < d->len; i++)
                    v |= (unsigned long)(unsigned char)d->p[off + i]
                        << (i * 8);
            size = 4;
        }
        for (i = 0; i < size; i++)
            b[i] = (char)(v >> (i * 8) & 255);
        data_put(d, off, b, size);
    } else if (n->kind == N_FNUM) {
        if (ty->kind == T_FLOAT) {
            f = (float)n->fnum;
            memcpy(b, &f, 4);
        } else if (ty->kind == T_DOUBLE) {
            g = (double)n->fnum;
            memcpy(b, &g, 8);
        } else {
            memcpy(b, &n->fnum, 10);
        }
        data_put(d, off, b, size);
    } else if (size == 8 && const_addr(n, &s, &add) && s) {
        r = xalloc(sizeof *r);
        r->offset = off;
        r->sym = s;
        r->addend = add;
        r->next = d->relocs;
        d->relocs = r;
        data_put(d, off, b, 8);
    } else {
        error_at(n->tok, "initializer is not a constant expression");
    }
}

static int char_array(const Type *ty)
{
    return ty->kind == T_ARRAY
        && (ty->base->kind <= T_UCHAR || ty->base->kind == T_INT)
        && ty->base->kind != T_VOID;
}

/* Another initializer in the current brace level? */
static int next_item(void)
{
    if (tok->id != P_COMMA || tok->next->id == P_RBRACE)
        return 0;
    tok = tok->next;
    return 1;
}

static Type *init_string(Data *d, long off, Type *ty)
{
    Data s;
    Type *st;
    Token *t;
    long n, elem;

    t = tok;
    memset(&s, 0, sizeof s);
    st = string_type(t, &s);
    elem = type_size(ty->base);
    if (type_size(st->base) != elem) {
        error_at(t, "string literal does not match the array type");
        return ty->len < 0 ? array_of(ty->base, st->len) : ty;
    }
    if (ty->len < 0)
        ty = array_of(ty->base, st->len);
    n = st->len;
    if (n > ty->len) {
        if (n - 1 > ty->len)
            error_at(t, "string literal is too long for the array");
        n = ty->len;
    }
    data_put(d, off, s.p, n * elem);
    return ty;
}

static Type *init_item(Data *d, long off, Type *ty, Member *m);

/* The elements of an aggregate, with its braces already handled. */
static Type *init_elements(Data *d, long off, Type *ty)
{
    long i;
    Member *m;

    if (ty->kind == T_ARRAY) {
        i = 0;
        do {
            init_item(d, off + i * type_size(ty->base), ty->base, NULL);
            i++;
        } while ((ty->len < 0 || i < ty->len) && next_item());
        return ty->len < 0 ? array_of(ty->base, i) : ty;
    }
    for (m = ty->rec->members; m && !m->name; m = m->next)
        ;
    while (m) {
        init_item(d, off + m->offset, m->type, m);
        do
            m = m->next;
        while (m && !m->name);
        if (ty->kind == T_UNION || !m || !next_item())
            break;
    }
    return ty;
}

static Type *init_item(Data *d, long off, Type *ty, Member *m)
{
    Token *t;
    int braced;

    t = tok;
    braced = accept(P_LBRACE);
    if (char_array(ty) && tok->kind == TK_STR
        && (type_size(ty->base) == 1) == (tok->name->s[0] != 'L')) {
        ty = init_string(d, off, ty);
    } else if (ty->kind == T_ARRAY || is_record(ty)) {
        ty = init_elements(d, off, ty);
    } else {
        t = tok;
        put_scalar(d, off, ty, m,
                   assign_conv(assignment(), ty, t, "initialization"));
    }
    if (braced) {
        if (next_item())
            fatal_at(tok, "too many initializers");
        accept(P_COMMA);
        expect(P_RBRACE);
    }
    return ty;
}

static Type *init_static(Sym *s, Type *ty)
{
    Data *d;

    d = xalloc(sizeof *d);
    if ((ty->kind == T_ARRAY || is_record(ty)) && tok->id != P_LBRACE
        && !(char_array(ty) && tok->kind == TK_STR)) {
        error_at(tok, "initializer for '%s' must be enclosed in braces",
                 type_name(ty));
        assignment();
    } else {
        ty = init_item(d, 0, ty, NULL);
    }
    s->data = d;
    s->defined = 1;
    return ty;
}

static Node *stmt_expr(Node *e)
{
    Node *n;

    n = new_node(N_EXPR, NULL, e->tok);
    n->a = e;
    return n;
}

/* The initializer of an automatic object. */
static Node *init_auto(Sym *s, Token *t)
{
    Node *n, *r;
    Sym *image;
    int braced;

    if (s->type->kind == T_ARRAY
        || (is_record(s->type) && tok->id == P_LBRACE)) {
        /* all constant, so copy a prebuilt image */
        image = new_static(unqual(s->type), ".Linit");
        image->type = init_static(image, s->type);
        image->referenced = 1;
        s->type = image->type;
        allocate(s);
        return stmt_expr(new_store(new_var(s, t), new_var(image, t), t));
    }
    allocate(s);
    braced = accept(P_LBRACE);
    r = assign_conv(assignment(), s->type, t, "initialization");
    if (braced) {
        if (next_item())
            fatal_at(tok, "too many initializers");
        accept(P_COMMA);
        expect(P_RBRACE);
    }
    n = new_store(new_var(s, t), r, t);
    return stmt_expr(n);
}

/* ---- declarations ---- */

static void declare_typedef(Token *name, Type *ty)
{
    declare(S_TYPEDEF, name, ty);
    if (tok->id == P_ASSIGN)
        fatal_at(tok, "typedef '%s' is initialized", name->name->s);
}

static void local_declarator(Spec *sp, Type *ty, Token *name, Node ***end)
{
    Sym *s;
    Node *n;

    if (sp->storage == K_TYPEDEF) {
        declare_typedef(name, ty);
        return;
    }
    if (ty->kind == T_FUNC || sp->storage == K_EXTERN) {
        if (sp->storage && sp->storage != K_EXTERN)
            error_at(name, "invalid storage class for function '%s'",
                     name->name->s);
        declare_linked(name, ty, K_EXTERN);
        if (tok->id == P_ASSIGN)
            fatal_at(tok, "'%s' has linkage and cannot be initialized here",
                     name->name->s);
        return;
    }
    s = declare(S_VAR, name, ty);
    if (sp->storage == K_STATIC) {
        Sym *st;

        st = new_static(ty, name->name->s);
        st->name = name->name;
        st->tok = name;
        st->defined = 1;
        name->name->ident->sym = st;
        if (accept(P_ASSIGN))
            st->type = init_static(st, ty);
        s = st;
    } else {
        s->is_register = sp->storage == K_REGISTER;
        s->is_local = 1;
        if (tok->id == P_ASSIGN) {
            if (ty->kind != T_ARRAY && !is_complete(ty))
                fatal_at(name, "'%s' has incomplete type '%s'",
                         name->name->s, type_name(ty));
            tok = tok->next;
            n = init_auto(s, name);
            **end = n;
            *end = &n->next;
            return;
        }
        if (is_complete(ty))
            allocate(s);
    }
    if (!is_complete(s->type)) {
        error_at(name, "'%s' has incomplete type '%s'", name->name->s,
                 type_name(s->type));
        s->type = ty_int;
        allocate(s);
    }
}

static void need_name(Token *name)
{
    if (!name)
        fatal_at(tok, "expected an identifier before '%s'",
                 tok->kind == TK_EOF ? "end of file" : tok->name->s);
}

static void check_empty_decl(Spec *sp)
{
    if (!sp->has_tag)
        error_at(sp->tok, "declaration declares nothing");
}

/* Appends the code for initializers at *end. */
static void local_declaration(Node ***end)
{
    Spec sp;
    Type *ty;
    Token *name;

    declspecs(&sp);
    if (tok->id == P_SEMI) {
        check_empty_decl(&sp);
        tok = tok->next;
        return;
    }
    do {
        name = NULL;
        ty = checked_declarator(sp.type, &name);
        need_name(name);
        local_declarator(&sp, ty, name, end);
    } while (accept(P_COMMA));
    expect(P_SEMI);
}

static void old_style_params(Type *ft)
{
    Param *p;
    Spec sp;
    Token *name, *t;
    Type *ty;

    while (tok->id != P_LBRACE) {
        t = tok;
        if (!is_typename(t))
            fatal_at(t, "expected '{' or a parameter declaration before "
                     "'%s'", t->kind == TK_EOF ? "end of file"
                     : t->name->s);
        declspecs(&sp);
        if (sp.storage && sp.storage != K_REGISTER)
            error_at(t, "invalid storage class for a parameter");
        if (tok->id == P_SEMI)
            error_at(t, "declaration declares nothing");
        else
            do {
                name = NULL;
                ty = checked_declarator(sp.type, &name);
                need_name(name);
                if (ty->kind == T_ARRAY)
                    ty = ptr_to(ty->base);
                else if (ty->kind == T_FUNC)
                    ty = ptr_to(ty);
                for (p = ft->params; p && p->name != name->name;
                     p = p->next)
                    ;
                if (!p) {
                    error_at(name, "'%s' is not a parameter",
                             name->name->s);
                } else if (p->type) {
                    error_at(name, "redeclaration of '%s'", name->name->s);
                } else {
                    p->type = ty;
                    p->is_register = sp.storage == K_REGISTER;
                }
                if (tok->id == P_ASSIGN)
                    fatal_at(tok, "parameter '%s' is initialized",
                             name->name->s);
            } while (accept(P_COMMA));
        expect(P_SEMI);
    }
    for (p = ft->params; p; p = p->next)
        if (!p->type)
            p->type = ty_int;
}

static void function_definition(Spec *sp, Type *ft, Token *name)
{
    Func f;
    Sym *s, *ps;
    Param *p;
    Binding *b, *nb;
    Label *l;
    int i;

    if (sp->storage && sp->storage != K_EXTERN && sp->storage != K_STATIC)
        error_at(name, "invalid storage class for function '%s'",
                 name->name->s);
    if (ft->oldstyle) {
        old_style_params(ft);
        ft->olddef = 1;
    }
    if (ft->base->kind != T_VOID && !is_complete(ft->base))
        error_at(name, "'%s' returns incomplete type '%s'", name->name->s,
                 type_name(ft->base));
    s = declare_linked(name, ft, sp->storage);
    if (s->defined)
        error_at(name, "redefinition of '%s'", name->name->s);
    s->defined = 1;
    memset(&f, 0, sizeof f);
    f.sym = s;
    f.params = ft->params;
    for (p = ft->params; p; p = p->next)
        f.nparams++;
    f.param_syms = xalloc((size_t)(f.nparams + 1) * sizeof *f.param_syms);
    cur_func = &f;
    labels = NULL;
    enter();
    for (b = ft->scope; b; b = b->next)
        if (b->is_tag) {
            nb = bind(b->name, 1);
            nb->tag_kind = b->tag_kind;
            nb->tag_type = b->tag_type;
        } else if (b->sym->kind == S_ENUMCONST) {
            bind(b->name, 0)->sym = b->sym;
        }
    for (p = ft->params, i = 0; p; p = p->next, i++) {
        if (!p->name) {
            error_at(p->tok, "parameter name omitted");
            continue;
        }
        if (!is_complete(p->type)) {
            error_at(p->tok, "parameter '%s' has incomplete type '%s'",
                     p->name->s, type_name(p->type));
            p->type = ty_int;
        }
        ps = declare(S_VAR, p->tok, p->type);
        ps->is_register = p->is_register;
        allocate(ps);
        f.param_syms[i] = ps;
    }
    f.body = compound();
    leave();
    for (l = labels; l; l = l->next)
        if (!l->defined)
            error_at(l->tok, "label '%s' is not defined", l->name->s);
    /* s->type may be a composite; the parameters are those of ft */
    if (!error_count)
        gen_function(&f);
    cur_func = NULL;
}

static void external_declaration(void)
{
    Spec sp;
    Type *ty;
    Token *name;
    Sym *s;
    int first;

    if (tok->id == P_SEMI) {
        error_at(tok, "stray ';' outside of a function");
        tok = tok->next;
        return;
    }
    declspecs(&sp);
    if (tok->id == P_SEMI && !sp.empty) {
        check_empty_decl(&sp);
        tok = tok->next;
        return;
    }
    first = 1;
    do {
        name = NULL;
        ty = checked_declarator(sp.type, &name);
        need_name(name);
        if (first && ty->kind == T_FUNC && sp.storage != K_TYPEDEF
            && (tok->id == P_LBRACE || (ty->oldstyle && is_typename(tok)))) {
            if (ty == sp.type)
                error_at(name, "function definition through a typedef");
            function_definition(&sp, ty, name);
            return;
        }
        first = 0;
        if (sp.empty)
            error_at(name, "declaration of '%s' has no type",
                     name->name->s);
        if (ty->kind == T_FUNC && ty->oldstyle && ty->params)
            error_at(name, "parameter names without types");
        if (sp.storage == K_TYPEDEF) {
            declare_typedef(name, ty);
            continue;
        }
        if (sp.storage == K_AUTO || sp.storage == K_REGISTER)
            error_at(name, "invalid storage class for '%s'", name->name->s);
        s = declare_linked(name, ty, sp.storage);
        if (ty->kind == T_FUNC) {
            if (tok->id == P_ASSIGN)
                fatal_at(tok, "function '%s' is initialized",
                         name->name->s);
            continue;
        }
        if (tok->id == P_ASSIGN) {
            if (s->defined)
                error_at(name, "redefinition of '%s'", name->name->s);
            if (ty->kind != T_ARRAY && !is_complete(ty))
                fatal_at(name, "'%s' has incomplete type '%s'",
                         name->name->s, type_name(ty));
            tok = tok->next;
            ty = init_static(s, ty);
            if (compatible(s->type, ty))
                s->type = composite(s->type, ty);
        } else if (sp.storage != K_EXTERN) {
            s->tentative = 1;
            if (sp.storage == K_STATIC && !is_complete(ty))
                error_at(name, "'%s' has incomplete type '%s'",
                         name->name->s, type_name(ty));
            if (ty->kind == T_VOID)
                error_at(name, "'%s' has type 'void'", name->name->s);
        }
    } while (accept(P_COMMA));
    expect(P_SEMI);
}

/* ---- statements ---- */

static Node *jump(int label, Token *t)
{
    Node *n;

    n = new_node(N_JUMP, NULL, t);
    n->label = label;
    return n;
}

static Node *labelled(int label, Token *t)
{
    Node *n, *l;

    l = new_node(N_LABEL, NULL, t);
    l->label = label;
    n = new_node(N_BLOCK, NULL, t);
    n->a = l;
    l->next = statement();
    return n;
}

static Label *find_label(Token *t)
{
    Label *l;

    for (l = labels; l; l = l->next)
        if (l->name == t->name)
            return l;
    l = xalloc(sizeof *l);
    l->name = t->name;
    l->tok = t;
    l->label = new_label();
    l->next = labels;
    labels = l;
    return l;
}

static Node *case_label(Token *t)
{
    Case *c, *o;
    long v;

    v = const_int("case label");
    expect(P_COLON);
    if (!cur_switch) {
        error_at(t, "'case' outside of a switch");
        return statement();
    }
    v = wrap(v, cur_switch->a->type);
    for (o = cur_switch->cases; o; o = o->next)
        if (o->value == v) {
            error_at(t, "duplicate case value %ld", v);
            break;
        }
    c = xalloc(sizeof *c);
    c->value = v;
    c->label = new_label();
    c->next = cur_switch->cases;
    cur_switch->cases = c;
    return labelled(c->label, t);
}

static Node *loop_body(Node *n)
{
    int brk, cont;

    brk = brk_label;
    cont = cont_label;
    brk_label = n->brk = new_label();
    cont_label = n->cont = new_label();
    n->c = statement();
    brk_label = brk;
    cont_label = cont;
    return n;
}

static Node *switch_statement(Token *t)
{
    Node *n, *outer;
    int brk;

    n = new_node(N_SWITCH, NULL, t);
    expect(P_LPAREN);
    n->a = decay(expression());
    expect(P_RPAREN);
    if (!is_integer(n->a->type)) {
        error_at(t, "switch expression has type '%s'",
                 type_name(n->a->type));
        n->a = new_num(0, ty_int, t);
    }
    n->a = new_cast(n->a, promoted(n->a->type), t);
    outer = cur_switch;
    brk = brk_label;
    cur_switch = n;
    brk_label = n->brk = new_label();
    n->b = statement();
    cur_switch = outer;
    brk_label = brk;
    return n;
}

static Node *return_statement(Token *t)
{
    Node *n;
    Type *ty;

    n = new_node(N_RETURN, NULL, t);
    ty = unqual(cur_func->sym->type->base);
    if (tok->id != P_SEMI) {
        n->a = expression();
        if (ty->kind == T_VOID) {
            error_at(t, "'return' with a value in a void function");
            n->a = NULL;
        } else {
            n->a = assign_conv(n->a, ty, t, "return");
        }
    }
    expect(P_SEMI);
    return n;
}

static Node *statement(void)
{
    Token *t;
    Node *n, *e;
    Label *l;

    t = tok;
    if (t->kind == TK_IDENT && !t->id && t->next->id == P_COLON) {
        tok = t->next->next;
        l = find_label(t);
        if (l->defined)
            error_at(t, "duplicate label '%s'", t->name->s);
        l->defined = 1;
        return labelled(l->label, t);
    }
    switch (t->id) {
    case P_LBRACE:
        enter();
        n = compound();
        leave();
        return n;
    case P_SEMI:
        tok = t->next;
        return new_node(N_BLOCK, NULL, t);
    case K_IF:
        tok = t->next;
        n = new_node(N_IF, NULL, t);
        n->a = condition("if");
        n->b = statement();
        if (accept(K_ELSE))
            n->c = statement();
        return n;
    case K_WHILE:
        tok = t->next;
        n = new_node(N_LOOP, NULL, t);
        n->a = condition("while");
        return loop_body(n);
    case K_DO:
        tok = t->next;
        n = loop_body(new_node(N_LOOP, NULL, t));
        n->post = 1;
        expect(K_WHILE);
        n->a = condition("do");
        expect(P_SEMI);
        return n;
    case K_FOR:
        tok = t->next;
        n = new_node(N_LOOP, NULL, t);
        expect(P_LPAREN);
        if (is_typename(tok))
            fatal_at(tok, "declarations in 'for' are not C89");
        e = NULL;
        if (tok->id != P_SEMI)
            e = stmt_expr(discard(decay(expression())));
        expect(P_SEMI);
        if (tok->id != P_SEMI) {
            n->a = decay(expression());
            if (!is_scalar(n->a->type)) {
                error_at(t, "for condition has type '%s'",
                         type_name(n->a->type));
                n->a = NULL;
            }
        }
        expect(P_SEMI);
        if (tok->id != P_RPAREN)
            n->b = discard(decay(expression()));
        expect(P_RPAREN);
        loop_body(n);
        if (!e)
            return n;
        e->next = n;
        n = new_node(N_BLOCK, NULL, t);
        n->a = e;
        return n;
    case K_SWITCH:
        tok = t->next;
        return switch_statement(t);
    case K_CASE:
        tok = t->next;
        return case_label(t);
    case K_DEFAULT:
        tok = t->next;
        expect(P_COLON);
        if (!cur_switch) {
            error_at(t, "'default' outside of a switch");
            return statement();
        }
        if (cur_switch->label)
            error_at(t, "duplicate 'default'");
        cur_switch->label = new_label();
        return labelled(cur_switch->label, t);
    case K_BREAK:
    case K_CONTINUE:
        tok = t->next;
        expect(P_SEMI);
        n = jump(t->id == K_BREAK ? brk_label : cont_label, t);
        if (!n->label)
            error_at(t, "'%s' outside of a loop%s", t->name->s,
                     t->id == K_BREAK ? " or switch" : "");
        return n;
    case K_GOTO:
        t = tok = t->next;
        if (t->kind != TK_IDENT || t->id)
            fatal_at(t, "expected a label after 'goto'");
        tok = t->next;
        expect(P_SEMI);
        return jump(find_label(t)->label, t);
    case K_RETURN:
        tok = t->next;
        return return_statement(t);
    }
    if (is_typename(t))
        fatal_at(t, "expected a statement before a declaration");
    n = stmt_expr(discard(decay(expression())));
    expect(P_SEMI);
    return n;
}

/* A brace-enclosed block; the caller manages the scope. */
static Node *compound(void)
{
    Node *n, **end;
    int seen;

    n = new_node(N_BLOCK, NULL, expect(P_LBRACE));
    end = &n->a;
    seen = 0;
    while (tok->id != P_RBRACE) {
        if (tok->kind == TK_EOF)
            fatal_at(tok, "expected '}' before end of file");
        if (is_typename(tok) && tok->next->id != P_COLON) {
            if (seen)
                error_at(tok, "declaration after a statement is not C89");
            local_declaration(&end);
        } else {
            seen = 1;
            *end = statement();
            end = &(*end)->next;
        }
    }
    tok = tok->next;
    return n;
}

/* ---- translation unit ---- */

static void declare_va_list(Token *t)
{
    static const char *const names[] = {
        "gp_offset", "fp_offset", "overflow_arg_area", "reg_save_area"
    };
    Type *ty;
    Member *m, **end;
    Token *name;
    int i;

    ty = new_type(T_STRUCT, NULL);
    ty->rec = xalloc(sizeof *ty->rec);
    end = &ty->rec->members;
    for (i = 0; i < 4; i++) {
        m = xalloc(sizeof *m);
        m->name = intern_str(names[i]);
        m->type = i < 2 ? ty_uint : ptr_to(ty_void);
        m->offset = i < 2 ? i * 4 : i * 8 - 8;
        *end = m;
        end = &m->next;
    }
    ty->rec->tag = intern_str("__va_list_tag");
    ty->rec->align = 8;
    ty->rec->size = 24;
    ty->rec->complete = 1;
    name = xalloc(sizeof *name);
    *name = *t;
    name->name = intern_str("__builtin_va_list");
    declare(S_TYPEDEF, name, array_of(ty, 1));
}

void parse_unit(Token *t)
{
    Sym *s;

    statics = NULL;
    statics_end = &statics;
    scope = NULL;
    depth = 0;
    label_count = static_count = 0;
    brk_label = cont_label = 0;
    cur_switch = NULL;
    cur_func = NULL;
    tok = t;
    declare_va_list(t);
    if (tok->kind == TK_EOF)
        error_at(tok, "a translation unit needs at least one declaration");
    while (tok->kind != TK_EOF)
        external_declaration();
    for (s = statics; s; s = s->next) {
        if (s->tentative && !s->defined) {
            if (s->type->kind == T_ARRAY && s->type->len < 0
                && is_complete(s->type->base))
                s->type = array_of(s->type->base, 1);
            if (!is_complete(s->type))
                error_at(s->tok, "'%s' has incomplete type '%s'",
                         s->name->s, type_name(s->type));
        }
        if (s->is_static && s->has_linkage && s->referenced
            && !s->defined && !s->tentative)
            error_at(s->tok, "'%s' used but never defined", s->name->s);
    }
}
