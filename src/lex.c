/* lex.c - translation phases 1 to 3: trigraphs, line splicing, and
 * splitting the source into preprocessing tokens */
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include "cc.h"

static const struct { const char *s; int id; } puncts[] = {
    /* longest first */
    {"...", P_ELLIPSIS}, {"<<=", P_SHLEQ}, {">>=", P_SHREQ},
    {"->", P_ARROW}, {"++", P_INC}, {"--", P_DEC}, {"<<", P_SHL},
    {">>", P_SHR}, {"<=", P_LE}, {">=", P_GE}, {"==", P_EQ},
    {"!=", P_NE}, {"&&", P_ANDAND}, {"||", P_OROR}, {"*=", P_MULEQ},
    {"/=", P_DIVEQ}, {"%=", P_MODEQ}, {"+=", P_ADDEQ}, {"-=", P_SUBEQ},
    {"&=", P_ANDEQ}, {"^=", P_XOREQ}, {"|=", P_OREQ}, {"##", P_HASHHASH},
    {"[", P_LBRACK}, {"]", P_RBRACK}, {"(", P_LPAREN}, {")", P_RPAREN},
    {"{", P_LBRACE}, {"}", P_RBRACE}, {".", P_DOT}, {"&", P_AND},
    {"*", P_STAR}, {"+", P_PLUS}, {"-", P_MINUS}, {"~", P_TILDE},
    {"!", P_NOT}, {"/", P_SLASH}, {"%", P_PERCENT}, {"<", P_LT},
    {">", P_GT}, {"^", P_XOR}, {"|", P_OR}, {"?", P_QUEST},
    {":", P_COLON}, {";", P_SEMI}, {"=", P_ASSIGN}, {",", P_COMMA},
    {"#", P_HASH}
};

static const struct { const char *s; int id; } keywords[] = {
    {"auto", K_AUTO}, {"break", K_BREAK}, {"case", K_CASE},
    {"char", K_CHAR}, {"const", K_CONST}, {"continue", K_CONTINUE},
    {"default", K_DEFAULT}, {"do", K_DO}, {"double", K_DOUBLE},
    {"else", K_ELSE}, {"enum", K_ENUM}, {"extern", K_EXTERN},
    {"float", K_FLOAT}, {"for", K_FOR}, {"goto", K_GOTO}, {"if", K_IF},
    {"int", K_INT}, {"long", K_LONG}, {"register", K_REGISTER},
    {"return", K_RETURN}, {"short", K_SHORT}, {"signed", K_SIGNED},
    {"sizeof", K_SIZEOF}, {"static", K_STATIC}, {"struct", K_STRUCT},
    {"switch", K_SWITCH}, {"typedef", K_TYPEDEF}, {"union", K_UNION},
    {"unsigned", K_UNSIGNED}, {"void", K_VOID}, {"volatile", K_VOLATILE},
    {"while", K_WHILE},
    {"__builtin_va_start", K_VA_START}, {"__builtin_va_arg", K_VA_ARG},
    {"__builtin_va_end", K_VA_END}, {"__builtin_huge_val", K_HUGE_VAL}
};

void lex_init(void)
{
    size_t i;

    for (i = 0; i < sizeof puncts / sizeof puncts[0]; i++)
        intern_str(puncts[i].s)->punct = puncts[i].id;
    for (i = 0; i < sizeof keywords / sizeof keywords[0]; i++)
        intern_str(keywords[i].s)->keyword = keywords[i].id;
}

char *read_file(const char *path, size_t *len)
{
    FILE *f;
    Buf b;
    char tmp[4096];
    size_t n;

    f = fopen(path, "rb");
    if (!f)
        return NULL;
    memset(&b, 0, sizeof b);
    while ((n = fread(tmp, 1, sizeof tmp, f)) > 0)
        buf_put(&b, tmp, n);
    if (ferror(f)) {
        fclose(f);
        return NULL;
    }
    fclose(f);
    buf_putc(&b, 0);
    *len = b.len - 1;
    return b.p;
}

/* Phases 1 and 2.  Deleted newlines are remembered in `lines`, which maps
 * each output character to its physical line. */
static char *splice(const char *src, size_t n, int **lines, size_t *outlen)
{
    static const char from[] = "=/'()!<>-", to[] = "#\\^[]|{}~";
    char *out;
    int *ln, line;
    size_t i, o;
    char c;
    const char *q;

    out = malloc(n + 3);
    ln = malloc((n + 3) * sizeof *ln);
    if (!out || !ln)
        die("out of memory");
    line = 1;
    i = o = 0;
    while (i < n) {
        c = src[i++];
        if (c == '?' && i + 1 < n && src[i] == '?' && src[i + 1]
            && (q = strchr(from, src[i + 1])) != NULL) {
            c = to[q - from];
            i += 2;
        }
        if (c == '\r' && i < n && src[i] == '\n')
            c = src[i++];
        if (c == '\\' && i < n
            && (src[i] == '\n'
                || (src[i] == '\r' && i + 1 < n && src[i + 1] == '\n'))) {
            i += src[i] == '\r' ? 2 : 1;
            line++;
            continue;
        }
        out[o] = c;
        ln[o++] = line;
        if (c == '\n')
            line++;
    }
    if (o > 0 && out[o - 1] != '\n') {
        out[o] = '\n';
        ln[o++] = line;
    }
    out[o] = 0;
    ln[o] = line;
    *lines = ln;
    *outlen = o;
    return out;
}

static int is_id(int c)
{
    return isalnum((unsigned char)c) || c == '_';
}

Token *lex_buffer(const char *file, const char *src, size_t len)
{
    Token head, *last, *t, err;
    char *text, *p, *q, *end;
    int *lines, bol, space, kind, id, quote;
    size_t n, i;

    text = splice(src, len, &lines, &n);
    memset(&head, 0, sizeof head);
    memset(&err, 0, sizeof err);
    err.file = file;
    last = &head;
    bol = 1;
    space = 0;
    p = text;
    end = text + n;
    for (;;) {
        if (p < end && *p == '\n') {
            bol = 1;
            space = 0;
            p++;
            continue;
        }
        if (p < end && (*p == ' ' || *p == '\t' || *p == '\v'
                        || *p == '\f' || *p == '\r')) {
            if (space < 2)
                space = *p == '\v' || *p == '\f' ? 2 : 1;
            p++;
            continue;
        }
        if (p < end && p[0] == '/' && p[1] == '*') {
            err.line = lines[p - text];
            for (p += 2; p < end && !(p[0] == '*' && p[1] == '/'); p++)
                ;
            if (p >= end)
                fatal_at(&err, "unterminated comment");
            p += 2;
            if (!space)
                space = 1;
            continue;
        }
        q = p;
        id = 0;
        if (p >= end) {
            kind = TK_EOF;
        } else if (isdigit((unsigned char)*p)
                   || (*p == '.' && isdigit((unsigned char)p[1]))) {
            kind = TK_NUM;
            while (is_id(*q) || *q == '.'
                   || ((*q == '+' || *q == '-')
                       && (q[-1] == 'e' || q[-1] == 'E')))
                q++;
        } else if (*p == '"' || *p == '\''
                   || (*p == 'L' && (p[1] == '"' || p[1] == '\''))) {
            if (*q == 'L')
                q++;
            quote = *q++;
            kind = quote == '"' ? TK_STR : TK_CHAR;
            while (*q != quote && *q != '\n' && q < end) {
                if (*q == '\\' && q[1] != '\n')
                    q++;
                q++;
            }
            if (*q == quote) {
                q++;
            } else {
                /* fine in skipped groups; the parser rejects it */
                kind = TK_OTHER;
                q = p + 1;
            }
        } else if (is_id(*p)) {
            kind = TK_IDENT;
            while (is_id(*q))
                q++;
        } else {
            kind = TK_OTHER;
            q = p + 1;
            for (i = 0; i < sizeof puncts / sizeof puncts[0]; i++)
                if (strncmp(p, puncts[i].s, strlen(puncts[i].s)) == 0) {
                    kind = TK_PUNCT;
                    id = puncts[i].id;
                    q = p + strlen(puncts[i].s);
                    break;
                }
        }
        t = xalloc(sizeof *t);
        t->kind = kind;
        t->id = id;
        t->name = intern(p, (size_t)(q - p));
        t->file = file;
        t->line = lines[p - text];
        t->bol = (char)bol;
        t->space = (char)space;
        last->next = t;
        last = t;
        if (kind == TK_EOF) {
            t->bol = 1;
            break;
        }
        bol = space = 0;
        p = q;
    }
    free(text);
    free(lines);
    return head.next;
}

static int digit_value(int c)
{
    static const char digits[] = "0123456789abcdef";
    const char *q;

    if (!c)
        return 99;
    q = strchr(digits, tolower((unsigned char)c));
    return q ? (int)(q - digits) : 99;
}

/* Returns the T_* kind of an integer constant.  With as_long, int has the
 * range of long, as in #if expressions. */
int int_literal(const Token *t, unsigned long *v, int as_long)
{
    const char *s;
    unsigned long n;
    int base, d, over, us, ls;

    s = t->name->s;
    base = 10;
    n = 0;
    over = us = ls = 0;
    if (*s == '0') {
        base = 8;
        if ((s[1] == 'x' || s[1] == 'X') && digit_value(s[2]) < 16) {
            base = 16;
            s += 2;
        }
    }
    while ((d = digit_value(*s)) < base) {
        if (n > (~0UL - (unsigned long)d) / (unsigned long)base)
            over = 1;
        n = n * (unsigned long)base + (unsigned long)d;
        s++;
    }
    for (; *s; s++) {
        if ((*s == 'u' || *s == 'U') && !us)
            us = 1;
        else if ((*s == 'l' || *s == 'L') && !ls)
            ls = 1;
        else {
            if ((*s == 'l' || *s == 'L') && ls)
                error_at(t, "'long long' constants are not C89");
            else
                error_at(t, "invalid integer constant '%s'", t->name->s);
            break;
        }
    }
    if (over)
        error_at(t, "integer constant '%s' is too large", t->name->s);
    *v = n;
    if (!as_long && !ls) {
        if (!us && n <= 0x7fffffffUL)
            return T_INT;
        if ((us || base != 10) && n <= 0xffffffffUL)
            return T_UINT;
    }
    return us || n > ~0UL >> 1 ? T_ULONG : T_LONG;
}

/* Decode one source character or escape sequence, advancing *s. */
unsigned long char_escape(const char **s, const Token *t, int wide)
{
    static const char from[] = "'\"?\\abfnrtv";
    static const char to[] = "'\"?\\\a\b\f\n\r\t\v";
    const char *p, *q;
    unsigned long v, max;
    int c, i, over;

    p = *s;
    c = (unsigned char)*p++;
    if (c != '\\') {
        *s = p;
        return (unsigned long)c;
    }
    max = wide ? 0xffffffffUL : 0xffUL;
    v = 0;
    over = 0;
    c = *p++;
    if (c >= '0' && c <= '7') {
        v = (unsigned long)(c - '0');
        for (i = 0; i < 2 && *p >= '0' && *p <= '7'; i++)
            v = v * 8 + (unsigned long)(*p++ - '0');
        over = v > max;
    } else if (c == 'x') {
        if (digit_value(*p) > 15)
            error_at(t, "\\x used with no following hex digits");
        while (digit_value(*p) < 16) {
            v = v * 16 + (unsigned long)digit_value(*p++);
            if (v > max) {
                over = 1;
                v &= max;
            }
        }
    } else if (c && (q = strchr(from, c)) != NULL) {
        v = (unsigned long)(unsigned char)to[q - from];
    } else {
        error_at(t, "unknown escape sequence '\\%c'", c);
        v = (unsigned long)(unsigned char)c;
    }
    if (over)
        error_at(t, "escape sequence out of range");
    *s = p;
    return v & max;
}

long char_literal(const Token *t)
{
    const char *s;
    int wide, n;
    unsigned long v;

    s = t->name->s;
    wide = *s == 'L';
    s += wide + 1;
    v = 0;
    for (n = 0; *s != '\''; n++) {
        if (wide)
            v = char_escape(&s, t, 1);
        else
            v = v << 8 | char_escape(&s, t, 0);
    }
    if (n == 0)
        error_at(t, "empty character constant");
    if (n == 1 && !wide)
        return (long)(signed char)v;
    if (n > 1)
        warn_at(t, "multi-character character constant");
    return (long)(int)(unsigned)v;
}
