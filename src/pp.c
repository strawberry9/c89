/* pp.c - translation phase 4: directives and macro expansion.
 *
 * Macro expansion is Dave Prosser's algorithm: every token carries the set
 * of macro names ("hide set") that must not be expanded in it again. */
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "cc.h"

typedef struct Hide {
    Name *name;
    struct Hide *next;
} Hide;

enum { M_PLAIN, M_LINE, M_FILE, M_DEFINED };

typedef struct Macro {
    int special;
    int predefined;
    int funclike;
    int nparams;
    Name **params;
    Token *body;              /* ends with TK_EOF */
} Macro;

typedef struct Cond {
    Token *tok;
    int taken;                /* a group was already selected */
    int in_else;
    struct Cond *outer;
} Cond;

typedef struct List {
    Token *head, *last;
} List;

typedef struct Path {
    const char *dir;
    struct Path *next;
} Path;

static Path *paths, **paths_end = &paths;
static List output;
static Name *n_defined, *n_line;

static Token *expand_all(Token *t);

/* ---- token lists ---- */

static void add(List *l, Token *t)
{
    t->next = NULL;
    if (l->last)
        l->last->next = t;
    else
        l->head = t;
    l->last = t;
}

static Token *copy(const Token *t)
{
    Token *n;

    n = xalloc(sizeof *n);
    *n = *t;
    n->next = NULL;
    return n;
}

static Token *eof_like(const Token *t)
{
    Token *n;

    n = copy(t);
    n->kind = TK_EOF;
    n->id = 0;
    n->name = intern("", 0);
    n->bol = 1;
    return n;
}

/* Detach the rest of the current line; *rest gets what follows it. */
static Token *take_line(Token *t, Token **rest)
{
    List l;

    l.head = l.last = NULL;
    while (!t->bol && t->kind != TK_EOF) {
        Token *next;

        next = t->next;
        if (t->space == 2) {
            error_at(t, "vertical tab or form feed in a directive");
            t->space = 1;
        }
        add(&l, t);
        t = next;
    }
    *rest = t;
    add(&l, eof_like(l.last ? l.last : t));
    return l.head;
}

/* ---- hide sets ---- */

static int hidden(const Hide *h, const Name *n)
{
    for (; h; h = h->next)
        if (h->name == n)
            return 1;
    return 0;
}

static Hide *hide_add(Hide *h, Name *n)
{
    Hide *p;

    if (hidden(h, n))
        return h;
    p = xalloc(sizeof *p);
    p->name = n;
    p->next = h;
    return p;
}

static Hide *hide_union(Hide *a, Hide *b)
{
    if (!a || a == b)
        return b;
    for (; b; b = b->next)
        a = hide_add(a, b->name);
    return a;
}

static Hide *hide_common(Hide *a, Hide *b)
{
    Hide *r;

    if (a == b)
        return a;
    r = NULL;
    for (; a; a = a->next)
        if (hidden(b, a->name))
            r = hide_add(r, a->name);
    return r;
}

/* ---- macro expansion ---- */

static Token *relex(const Token *like, const char *s, size_t n)
{
    Token *t, *p;

    t = lex_buffer(like->file, s, n);
    for (p = t; p; p = p->next)
        p->line = like->line;
    t->bol = like->bol;
    t->space = like->space;
    return t;
}

static void quote_into(Buf *b, const char *s)
{
    for (; *s; s++) {
        if (*s == '"' || *s == '\\')
            buf_putc(b, '\\');
        buf_putc(b, *s);
    }
}

static Token *stringize(const Token *hash, const Token *arg)
{
    Buf b;
    const Token *t;
    Token *r;

    memset(&b, 0, sizeof b);
    buf_putc(&b, '"');
    for (t = arg; t->kind != TK_EOF; t = t->next) {
        if (t != arg && (t->space || t->bol))
            buf_putc(&b, ' ');
        if (t->kind == TK_STR || t->kind == TK_CHAR)
            quote_into(&b, t->name->s);
        else
            buf_puts(&b, t->name->s);
    }
    buf_putc(&b, '"');
    /* not relexed: the spelling must not get trigraph treatment again */
    r = copy(hash);
    r->kind = TK_STR;
    r->id = 0;
    r->name = intern(b.p, b.len);
    if (b.len >= 3 && b.p[b.len - 2] == '\\') {
        size_t i, k;

        for (k = 0, i = b.len - 2; b.p[i] == '\\'; i--)
            k++;
        if (k % 2)
            error_at(hash, "'#' does not produce a valid string literal");
    }
    free(b.p);
    return r;
}

/* Replace *a by the token spelled a then b. */
static void paste(Token *a, const Token *b)
{
    Buf s;
    Token *t;

    memset(&s, 0, sizeof s);
    buf_puts(&s, a->name->s);
    buf_puts(&s, b->name->s);
    t = relex(a, s.p, s.len);
    if (t->kind == TK_EOF || t->next->kind != TK_EOF)
        error_at(a, "pasting '%s' and '%s' does not give a valid token",
                 a->name->s, b->name->s);
    a->kind = t->kind;
    a->id = t->id;
    a->name = t->name;
    a->hide = hide_common(a->hide, b->hide);
    free(s.p);
}

static int param_index(const Macro *m, const Token *t)
{
    int i;

    if (t->kind == TK_IDENT)
        for (i = 0; i < m->nparams; i++)
            if (m->params[i] == t->name)
                return i;
    return -1;
}

/* Collect the arguments of a call; t is the '('.  Returns the ')'. */
static Token *collect_args(Macro *m, Token *name, Token *t, Token **args)
{
    List l;
    int n, depth;
    Token *c;

    n = 0;
    depth = 0;
    l.head = l.last = NULL;
    for (t = t->next;; t = t->next) {
        if (t->kind == TK_EOF)
            fatal_at(name, "unterminated call of macro '%s'",
                     name->name->s);
        if (depth == 0 && (t->id == P_COMMA || t->id == P_RPAREN)) {
            add(&l, eof_like(t));
            if (n < m->nparams)
                args[n] = l.head;
            else if (m->nparams > 0 || l.head->kind != TK_EOF
                     || t->id == P_COMMA)
                n = m->nparams;       /* too many: reported below */
            n++;
            l.head = l.last = NULL;
            if (t->id == P_RPAREN)
                break;
            continue;
        }
        if (t->id == P_LPAREN)
            depth++;
        else if (t->id == P_RPAREN)
            depth--;
        c = copy(t);
        if (c->bol) {
            c->bol = 0;
            c->space = 1;
        }
        add(&l, c);
    }
    if (m->nparams == 0 && n == 1)
        n = 0;
    if (n != m->nparams)
        fatal_at(name, "macro '%s' takes %d argument%s", name->name->s,
                 m->nparams, m->nparams == 1 ? "" : "s");
    return t;
}

static Token *substitute(Macro *m, Token *name, Token **args, Hide *hide,
                         Token *rest)
{
    List out, piece;
    Token *b, *a, *c, **expanded;
    int i, glue, empty;

    expanded = xalloc((size_t)(m->nparams + 1) * sizeof *expanded);
    out.head = out.last = NULL;
    glue = empty = 0;
    for (b = m->body; b->kind != TK_EOF; b = b->next) {
        if (b->id == P_HASHHASH) {
            glue = 1;
            continue;
        }
        piece.head = piece.last = NULL;
        if (m->funclike && b->id == P_HASH) {
            c = stringize(b, args[param_index(m, b->next)]);
            b = b->next;
            add(&piece, c);
        } else if ((i = param_index(m, b)) >= 0) {
            if (glue || b->next->id == P_HASHHASH) {
                a = args[i];
            } else {
                if (!expanded[i])
                    expanded[i] = expand_all(args[i]);
                a = expanded[i];
            }
            for (; a->kind != TK_EOF; a = a->next) {
                c = copy(a);
                c->bol = 0;
                if (!piece.head)
                    c->space = b->space;
                add(&piece, c);
            }
        } else {
            c = copy(b);
            c->line = name->line;
            c->file = name->file;
            c->bol = 0;
            add(&piece, c);
        }
        if (glue) {
            glue = 0;
            if (!piece.head)
                continue;
            if (!empty) {
                paste(out.last, piece.head);
                piece.head = piece.head->next;
            }
            empty = 0;
        } else {
            empty = !piece.head;
        }
        while (piece.head) {
            c = piece.head->next;
            add(&out, piece.head);
            piece.head = c;
        }
    }
    for (a = out.head; a; a = a->next) {
        a->hide = hide_union(a->hide, hide);
        if (a->line == 0)
            a->line = name->line;
    }
    if (!out.head)
        return rest;
    out.head->bol = name->bol;
    out.head->space = name->space;
    out.last->next = rest;
    return out.head;
}

/* If t starts a macro invocation, replace it.  Returns NULL if not. */
static Token *expand(Token *t)
{
    Macro *m;
    Token **args, *p, *r;
    Buf b;
    char num[32];

    if (t->kind != TK_IDENT || (m = t->name->macro) == NULL
        || hidden(t->hide, t->name))
        return NULL;
    if (m->special) {
        memset(&b, 0, sizeof b);
        r = copy(t);
        if (m->special == M_LINE) {
            sprintf(num, "%d", t->line);
            r->kind = TK_NUM;
            r->name = intern_str(num);
        } else {
            buf_putc(&b, '"');
            quote_into(&b, t->file);
            buf_putc(&b, '"');
            r->kind = TK_STR;
            r->name = intern(b.p, b.len);
            free(b.p);
        }
        r->next = t->next;
        return r;
    }
    if (!m->funclike)
        return substitute(m, t, NULL, hide_add(t->hide, t->name), t->next);
    if (t->next->id != P_LPAREN)
        return NULL;
    args = xalloc((size_t)(m->nparams + 1) * sizeof *args);
    p = collect_args(m, t, t->next, args);
    return substitute(m, t, args,
                      hide_add(hide_common(t->hide, p->hide), t->name),
                      p->next);
}

/* Fully expand a TK_EOF-terminated list; the list itself is not changed. */
static Token *expand_all(Token *t)
{
    List l;
    Token *r;

    l.head = l.last = NULL;
    while (t->kind != TK_EOF) {
        r = expand(t);
        if (r) {
            t = r;
            continue;
        }
        add(&l, copy(t));
        t = t->next;
    }
    add(&l, copy(t));
    return l.head;
}

/* ---- #if expressions ---- */

typedef struct Val {
    long v;
    int uns;
} Val;

static Token *et;             /* cursor of the expression evaluator */
static Val ev_cond(int live);

static Val ev_primary(int live)
{
    Val r;
    unsigned long u;
    int id;

    r.v = 0;
    r.uns = 0;
    id = et->id;
    if (et->kind == TK_NUM) {
        r.uns = int_literal(et, &u, 1) == T_ULONG;
        r.v = (long)u;
        et = et->next;
    } else if (et->kind == TK_CHAR) {
        r.v = char_literal(et);
        et = et->next;
    } else if (et->kind == TK_IDENT) {
        et = et->next;
    } else if (id == P_LPAREN) {
        et = et->next;
        r = ev_cond(live);
        if (et->id != P_RPAREN)
            fatal_at(et, "missing ')' in preprocessor expression");
        et = et->next;
    } else if (id == P_PLUS || id == P_MINUS || id == P_TILDE
               || id == P_NOT) {
        et = et->next;
        r = ev_primary(live);
        if (id == P_MINUS)
            r.v = (long)-(unsigned long)r.v;
        else if (id == P_TILDE)
            r.v = ~r.v;
        else if (id == P_NOT) {
            r.v = !r.v;
            r.uns = 0;
        }
    } else {
        fatal_at(et, "invalid preprocessor expression");
    }
    return r;
}

static int precedence(int id)
{
    switch (id) {
    case P_STAR: case P_SLASH: case P_PERCENT: return 10;
    case P_PLUS: case P_MINUS: return 9;
    case P_SHL: case P_SHR: return 8;
    case P_LT: case P_GT: case P_LE: case P_GE: return 7;
    case P_EQ: case P_NE: return 6;
    case P_AND: return 5;
    case P_XOR: return 4;
    case P_OR: return 3;
    case P_ANDAND: return 2;
    case P_OROR: return 1;
    }
    return 0;
}

static Val ev_binary(int min, int live)
{
    Val a, b;
    int op, prec, u;
    unsigned long x, y;

    a = ev_primary(live);
    while ((prec = precedence(op = et->id)) >= min && prec > 0) {
        Token *t;

        t = et;
        et = et->next;
        if (op == P_ANDAND || op == P_OROR) {
            b = ev_binary(prec + 1, live && (op == P_ANDAND) == (a.v != 0));
            a.v = op == P_ANDAND ? a.v && b.v : a.v || b.v;
            a.uns = 0;
            continue;
        }
        b = ev_binary(prec + 1, live);
        u = a.uns || b.uns;
        x = (unsigned long)a.v;
        y = (unsigned long)b.v;
        switch (op) {
        case P_STAR: a.v = (long)(x * y); break;
        case P_SLASH:
        case P_PERCENT:
            if (y == 0) {
                if (live)
                    error_at(t, "division by zero in #if");
                a.v = 0;
            } else if (u) {
                a.v = (long)(op == P_SLASH ? x / y : x % y);
            } else if (b.v == -1) {
                a.v = op == P_SLASH ? (long)-x : 0;
            } else {
                a.v = op == P_SLASH ? a.v / b.v : a.v % b.v;
            }
            break;
        case P_PLUS: a.v = (long)(x + y); break;
        case P_MINUS: a.v = (long)(x - y); break;
        case P_SHL:
            a.v = (long)(x << (y & 63));
            u = a.uns;
            break;
        case P_SHR:
            u = a.uns;
            a.v = u ? (long)(x >> (y & 63)) : a.v >> (y & 63);
            break;
        case P_LT: a.v = u ? x < y : a.v < b.v; u = 0; break;
        case P_GT: a.v = u ? x > y : a.v > b.v; u = 0; break;
        case P_LE: a.v = u ? x <= y : a.v <= b.v; u = 0; break;
        case P_GE: a.v = u ? x >= y : a.v >= b.v; u = 0; break;
        case P_EQ: a.v = x == y; u = 0; break;
        case P_NE: a.v = x != y; u = 0; break;
        case P_AND: a.v = (long)(x & y); break;
        case P_XOR: a.v = (long)(x ^ y); break;
        case P_OR: a.v = (long)(x | y); break;
        }
        a.uns = u;
    }
    return a;
}

static Val ev_cond(int live)
{
    Val c, a, b;

    c = ev_binary(1, live);
    if (et->id != P_QUEST)
        return c;
    et = et->next;
    a = ev_cond(live && c.v);
    if (et->id != P_COLON)
        fatal_at(et, "missing ':' in preprocessor expression");
    et = et->next;
    b = ev_cond(live && !c.v);
    a.uns = b.uns = a.uns || b.uns;
    return c.v ? a : b;
}

static int eval_if(Token *line, Token *dir)
{
    List l;
    Token *t, *n;
    int paren;
    Val v;

    if (line->kind == TK_EOF)
        fatal_at(dir, "#%s with no expression", dir->name->s);
    l.head = l.last = NULL;
    for (t = line; t->kind != TK_EOF; t = n) {
        n = t->next;
        if (t->name == n_defined) {
            paren = n->id == P_LPAREN;
            if (paren)
                n = n->next;
            if (n->kind != TK_IDENT)
                fatal_at(t, "'defined' needs an identifier");
            t = copy(t);
            t->kind = TK_NUM;
            t->name = intern_str(n->name->macro ? "1" : "0");
            n = n->next;
            if (paren) {
                if (n->id != P_RPAREN)
                    fatal_at(t, "missing ')' after 'defined'");
                n = n->next;
            }
        }
        add(&l, t);
    }
    add(&l, eof_like(dir));
    et = expand_all(l.head);
    v = ev_cond(1);
    if (et->kind != TK_EOF)
        fatal_at(dir, "garbage at end of #%s expression", dir->name->s);
    return v.v != 0;
}

/* ---- directives ---- */

static int same_macro(const Macro *a, const Macro *b)
{
    int i;
    const Token *s, *t;

    if (a->special || a->funclike != b->funclike
        || a->nparams != b->nparams)
        return 0;
    for (i = 0; i < a->nparams; i++)
        if (a->params[i] != b->params[i])
            return 0;
    for (s = a->body, t = b->body; s->kind != TK_EOF; s = s->next) {
        if (s->name != t->name || (s != a->body && s->space != t->space))
            return 0;
        t = t->next;
    }
    return t->kind == TK_EOF;
}

static void define(Token *t)
{
    Token *name, *b;
    Macro *m;
    Name *params[256];
    int i;

    name = t;
    if (name->kind != TK_IDENT)
        fatal_at(name, "macro name must be an identifier");
    if (name->name == n_defined
        || (name->name->macro && name->name->macro->predefined)) {
        error_at(name, "'%s' cannot be redefined", name->name->s);
        return;
    }
    m = xalloc(sizeof *m);
    t = t->next;
    if (t->id == P_LPAREN && !t->space) {
        m->funclike = 1;
        t = t->next;
        while (t->id != P_RPAREN) {
            if (t->id == P_ELLIPSIS)
                fatal_at(name, "variadic macros are not C89");
            if (t->kind != TK_IDENT || m->nparams >= 256)
                fatal_at(name, "invalid macro parameter list");
            for (i = 0; i < m->nparams; i++)
                if (params[i] == t->name)
                    error_at(name, "duplicate macro parameter '%s'",
                             t->name->s);
            params[m->nparams++] = t->name;
            t = t->next;
            if (t->id == P_COMMA && t->next->id != P_RPAREN)
                t = t->next;
            else if (t->id != P_RPAREN)
                fatal_at(name, "invalid macro parameter list");
        }
        t = t->next;
        m->params = xalloc((size_t)(m->nparams + 1) * sizeof *m->params);
        memcpy(m->params, params, (size_t)m->nparams * sizeof *params);
    } else if (t->kind != TK_EOF && !t->space) {
        error_at(name, "white space required after macro name");
    }
    m->body = t;
    for (b = t; b->kind != TK_EOF; b = b->next) {
        if (b->id == P_HASHHASH
            && (b == t || b->next->kind == TK_EOF))
            fatal_at(name, "'##' at end of macro '%s'", name->name->s);
        if (m->funclike && b->id == P_HASH && param_index(m, b->next) < 0)
            fatal_at(name, "'#' is not followed by a macro parameter");
    }
    if (name->name->macro && !same_macro(name->name->macro, m))
        error_at(name, "macro '%s' redefined differently", name->name->s);
    name->name->macro = m;
}

static void undefine(Token *t)
{
    if (t->kind != TK_IDENT)
        fatal_at(t, "macro name must be an identifier");
    if (t->name == n_defined
        || (t->name->macro && t->name->macro->predefined))
        error_at(t, "'%s' cannot be undefined", t->name->s);
    else
        t->name->macro = NULL;
}

static void process(const char *path, const char *src, size_t len,
                    int depth);

static int try_include(const char *dir, size_t dirlen, const char *name,
                       int depth)
{
    Buf b;
    char *src;
    size_t len;

    memset(&b, 0, sizeof b);
    buf_put(&b, dir, dirlen);
    if (dirlen && dir[dirlen - 1] != '/')
        buf_putc(&b, '/');
    buf_puts(&b, name);
    src = read_file(b.p, &len);
    if (!src) {
        free(b.p);
        return 0;
    }
    process(b.p, src, len, depth + 1);
    free(src);
    return 1;
}

static void include(Token *dir, Token *t, const char *path, int depth)
{
    Buf b;
    const char *slash;
    int quoted;
    Path *p;

    if (depth > 200)
        fatal_at(dir, "#include nested too deeply");
    if (t->kind != TK_STR && t->id != P_LT)
        t = expand_all(t);
    memset(&b, 0, sizeof b);
    quoted = t->kind == TK_STR && t->name->s[0] == '"';
    if (quoted) {
        buf_put(&b, t->name->s + 1, (size_t)t->name->len - 2);
        t = t->next;
    } else if (t->id == P_LT) {
        for (t = t->next; t->id != P_GT; t = t->next) {
            if (t->kind == TK_EOF)
                fatal_at(dir, "missing '>' in #include");
            if (t->space && b.len)
                buf_putc(&b, ' ');
            buf_puts(&b, t->name->s);
        }
        t = t->next;
    }
    if (b.len == 0)
        fatal_at(dir, "#include expects \"FILENAME\" or <FILENAME>");
    if (t->kind != TK_EOF)
        error_at(dir, "extra tokens after #include");
    if (b.p[0] == '/') {
        if (try_include("", 0, b.p, depth))
            return;
    } else {
        if (quoted) {
            slash = strrchr(path, '/');
            if (try_include(path, slash ? (size_t)(slash - path) + 1 : 0,
                            b.p, depth))
                return;
        }
        for (p = paths; p; p = p->next)
            if (try_include(p->dir, strlen(p->dir), b.p, depth))
                return;
    }
    fatal_at(dir, "cannot open include file '%s'", b.p);
}

static void line_directive(Token *dir, Token *t, Token *rest)
{
    long n;
    const char *s, *file;
    Buf b;
    int delta;

    if (t->kind != TK_NUM)
        t = expand_all(t);
    else
        t->next = expand_all(t->next);
    n = 0;
    if (t->kind == TK_NUM)
        for (s = t->name->s; *s >= '0' && *s <= '9' && n < 1000000000L; s++)
            n = n * 10 + (*s - '0');
    if (t->kind != TK_NUM || *s)
        fatal_at(dir, "#line needs a decimal line number");
    file = NULL;
    t = t->next;
    if (t->kind == TK_STR && t->name->s[0] == '"') {
        memset(&b, 0, sizeof b);
        for (s = t->name->s + 1; s[1];)
            buf_putc(&b, (int)char_escape(&s, t, 0));
        file = b.p ? b.p : "";
        t = t->next;
    }
    if (t->kind != TK_EOF)
        fatal_at(dir, "invalid #line directive");
    delta = (int)n - (dir->line + 1);
    for (;; rest = rest->next) {
        rest->line += delta;
        if (file)
            rest->file = file;
        if (rest->kind == TK_EOF)
            break;
    }
}

static void no_extra(const Token *dir, const Token *t)
{
    if (t->kind != TK_EOF)
        error_at(dir, "extra tokens after #%s", dir->name->s);
}

/* Skip to the directive that ends this group; returns its '#'. */
static Token *skip_group(Token *t)
{
    int depth;
    const char *s;

    depth = 0;
    for (; t->kind != TK_EOF; t = t->next) {
        if (!t->bol || t->id != P_HASH || t->next->bol)
            continue;
        s = t->next->name->s;
        if (strcmp(s, "if") == 0 || strcmp(s, "ifdef") == 0
            || strcmp(s, "ifndef") == 0)
            depth++;
        else if (strcmp(s, "endif") == 0) {
            if (depth-- == 0)
                return t;
        } else if (depth == 0
                   && (strcmp(s, "else") == 0 || strcmp(s, "elif") == 0))
            return t;
    }
    return t;
}

static void process(const char *path, const char *src, size_t len,
                    int depth)
{
    Token *t, *dir, *line, *r;
    Cond *conds, *c;
    const char *s;
    Buf b;
    int on;

    t = lex_buffer(intern_str(path)->s, src, len);
    conds = NULL;
    for (;;) {
        if (t->kind == TK_EOF) {
            if (conds)
                fatal_at(conds->tok, "unterminated conditional directive");
            if (depth == 0)
                add(&output, t);
            return;
        }
        if (!t->bol || t->id != P_HASH || t->hide) {
            r = expand(t);
            if (r) {
                t = r;
                continue;
            }
            r = t->next;
            if (t->kind == TK_IDENT && t->name->keyword)
                t->id = t->name->keyword;
            add(&output, t);
            t = r;
            continue;
        }
        dir = t->next;
        if (dir->bol) {                 /* null directive */
            t = dir;
            continue;
        }
        line = take_line(dir->next, &t);
        s = dir->name->s;
        if (strcmp(s, "define") == 0) {
            define(line);
        } else if (strcmp(s, "undef") == 0) {
            undefine(line);
            no_extra(dir, line->next ? line->next : line);
        } else if (strcmp(s, "include") == 0) {
            include(dir, line, path, depth);
        } else if (strcmp(s, "if") == 0 || strcmp(s, "ifdef") == 0
                   || strcmp(s, "ifndef") == 0) {
            if (s[2]) {
                if (line->kind != TK_IDENT)
                    fatal_at(dir, "#%s needs an identifier", s);
                no_extra(dir, line->next);
                on = (line->name->macro != NULL) == (s[2] == 'd');
            } else {
                on = eval_if(line, dir);
            }
            c = xalloc(sizeof *c);
            c->tok = dir;
            c->taken = on;
            c->outer = conds;
            conds = c;
            if (!on)
                t = skip_group(t);
        } else if (strcmp(s, "elif") == 0 || strcmp(s, "else") == 0) {
            if (!conds || conds->in_else)
                fatal_at(dir, "unexpected #%s", s);
            if (s[2] == 's') {
                no_extra(dir, line);
                conds->in_else = 1;
                on = !conds->taken;
            } else {
                on = !conds->taken && eval_if(line, dir);
            }
            if (on)
                conds->taken = 1;
            else
                t = skip_group(t);
        } else if (strcmp(s, "endif") == 0) {
            if (!conds)
                fatal_at(dir, "unexpected #endif");
            no_extra(dir, line);
            conds = conds->outer;
        } else if (strcmp(s, "line") == 0) {
            line_directive(dir, line, t);
        } else if (strcmp(s, "error") == 0) {
            memset(&b, 0, sizeof b);
            for (; line->kind != TK_EOF; line = line->next) {
                buf_putc(&b, ' ');
                buf_puts(&b, line->name->s);
            }
            fatal_at(dir, "#error%s", b.p ? b.p : "");
        } else if (strcmp(s, "pragma") != 0) {
            fatal_at(dir, "unknown directive '#%s'", s);
        }
    }
}

/* ---- interface ---- */

void pp_add_include(const char *dir)
{
    Path *p;

    p = xalloc(sizeof *p);
    p->dir = dir;
    *paths_end = p;
    paths_end = &p->next;
}

void pp_define(const char *arg)
{
    Buf b;
    const char *eq;

    memset(&b, 0, sizeof b);
    eq = strchr(arg, '=');
    if (eq) {
        buf_put(&b, arg, (size_t)(eq - arg));
        buf_putc(&b, ' ');
        buf_puts(&b, eq + 1);
    } else {
        buf_puts(&b, arg);
        buf_puts(&b, " 1");
    }
    define(lex_buffer("<command line>", b.p, b.len));
    free(b.p);
}

void pp_undef(const char *name)
{
    undefine(lex_buffer("<command line>", name, strlen(name)));
}

static void predefine(const char *name, int special, const char *text)
{
    Macro *m;

    m = xalloc(sizeof *m);
    m->special = special;
    m->predefined = 1;
    m->body = lex_buffer("<built-in>", text, strlen(text));
    intern_str(name)->macro = m;
}

void pp_init(void)
{
    static const char months[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
    char s[64];
    time_t now;
    struct tm *tm;

    output.head = output.last = NULL;
    n_defined = intern_str("defined");
    n_line = intern_str("__LINE__");
    now = time(NULL);
    tm = localtime(&now);
    predefine("__LINE__", M_LINE, "");
    predefine("__FILE__", M_FILE, "");
    predefine("__STDC__", M_PLAIN, "1");
    sprintf(s, "\"%.3s %2d %d\"", months + tm->tm_mon * 3, tm->tm_mday,
            tm->tm_year + 1900);
    predefine("__DATE__", M_PLAIN, s);
    sprintf(s, "\"%02d:%02d:%02d\"", tm->tm_hour, tm->tm_min, tm->tm_sec);
    predefine("__TIME__", M_PLAIN, s);
    pp_define("__x86_64__");
    pp_define("__linux__");
}

Token *preprocess(const char *path)
{
    char *src;
    size_t len;

    src = read_file(path, &len);
    if (!src)
        die("cannot read '%s'", path);
    process(path, src, len, 0);
    free(src);
    return output.head;
}

static int is_word_char(int c)
{
    return c == '_' || (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z')
        || (c >= 'a' && c <= 'z');
}

/* Would b, printed right after a, be read as part of a? */
static int may_join(const char *a, const char *b)
{
    static const char p[] = "+-<>&|=#.:/*%^!";
    int last, number;

    last = a[strlen(a) - 1];
    number = (*a >= '0' && *a <= '9') || (*a == '.' && a[1] >= '0'
                                          && a[1] <= '9');
    if (number && (*b == '.' || *b == '+' || *b == '-'))
        return 1;
    if (*a == '"' || *a == '\'')
        return 0;
    if (strchr(p, last) && strchr(p, *b))
        return 1;
    if (last == '.' && *b >= '0' && *b <= '9')
        return 1;
    if (strcmp(a, "L") == 0 && (*b == '"' || *b == '\''))
        return 1;
    return is_word_char(last) && is_word_char(*b);
}

void pp_print(Token *t, FILE *out)
{
    const char *file;
    const char *last;                 /* on this line, or NULL */
    int line;
    Buf b;

    file = NULL;
    line = 0;
    last = NULL;
    for (; t->kind != TK_EOF; t = t->next) {
        if (t->bol || t->file != file) {
            if (last)
                fputc('\n', out);
            line++;
            if (t->file != file || t->line < line || t->line > line + 8) {
                memset(&b, 0, sizeof b);
                quote_into(&b, t->file);
                fprintf(out, "#line %d \"%s\"\n", t->line, b.p ? b.p : "");
                free(b.p);
                file = t->file;
                line = t->line;
            }
            while (line < t->line) {
                fputc('\n', out);
                line++;
            }
            last = NULL;
        }
        /* not just around macros: an empty one leaves no trace */
        if (last && (t->space || may_join(last, t->name->s)))
            fputc(' ', out);
        fputs(t->name->s, out);
        last = t->name->s;
    }
    if (last)
        fputc('\n', out);
}
