/* A tokenizer and pretty-printer for a C-like language working on its own test input. */
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <stdarg.h>
#include <stdlib.h>
#define MAXARGS 4
typedef enum { K_ID, K_NUM, K_STR, K_PUNCT, K_KEYWORD, K_END } Kind;
typedef struct { Kind kind; const char *text; int len, line; } Tok;
typedef struct Expr Expr;
struct Expr { char op[3]; Tok tok; Expr *arg[MAXARGS]; int nargs; };
static const char *const keywords[] = { "if", "else", "while", "return", "let", 0 };
static const struct { char op[3]; unsigned prec : 7, right : 1; } binops[] = { { "=", 1, 1 }, { "||", 2, 0 }, { "&&", 3 }, { "==", 4 }, { "!=", 4 }, { "<", 5 }, { ">", 5 }, { "<=", 5 }, { ">=", 5 }, { "+", 6 }, { "-", 6 }, { "*", 7 }, { "/", 7 }, { "%", 7 } };
static const char *cur; static int line = 1, nodes; static Tok tok; static Expr store[256];
static void die(const char *fmt, ...) { va_list ap; va_start(ap, fmt); printf("line %d: ", line); vprintf(fmt, ap); putchar('\n'); va_end(ap); exit(0); }
static int is(const char *s) { return tok.kind != K_STR && (int)strlen(s) == tok.len && !strncmp(tok.text, s, tok.len); }
static void next(void)
{
    const char *const *k;
    for (;; cur++) { if (*cur == '\n') line++; if (*cur == '#') { while (cur[1] && cur[1] != '\n') cur++; continue; } if (!isspace((unsigned char)*cur)) break; }
    tok.text = cur; tok.line = line;
    if (!*cur) { tok.kind = K_END; tok.len = 0; return; }
    if (isalpha((unsigned char)*cur) || *cur == '_') { while (isalnum((unsigned char)*cur) || *cur == '_') ++cur; tok.kind = K_ID; tok.len = cur - tok.text; for (k = keywords; *k; ++k) if (is(*k)) tok.kind = K_KEYWORD; }
    else if (isdigit((unsigned char)*cur)) { (void)strtol(cur, (char **)&cur, 0); tok.kind = K_NUM; }
    else if (*cur == '"') { do if (*cur == '\\') cur++; while (*++cur != '"'); cur++; tok.kind = K_STR; }
    else { cur += strchr("=!<>|&", *cur) && (cur[1] == '=' || (cur[1] == *cur && (*cur == '|' || *cur == '&'))) ? 2 : 1; tok.kind = K_PUNCT; }
    tok.len = cur - tok.text;
}
static void want(const char *s) { if (!is(s)) die("expected %s before %.*s", s, tok.len, tok.text); next(); }
static Expr *mk(const char *op, int n, ...) { Expr *e = &store[nodes++]; va_list ap; int i; strcpy(e->op, op); e->tok = tok; e->nargs = n; va_start(ap, n); for (i = 0; i < n; i++) e->arg[i] = va_arg(ap, Expr *); va_end(ap); return e; }
static Expr *expr(int prec);
static Expr *unary(void)
{
    Expr *e;
    if (is("-") || is("!")) { char op[3] = { 'u' }; op[1] = *tok.text; next(); return mk(op, 1, unary()); }
    if (is("(")) { next(); e = expr(1); want(")"); } else if (tok.kind == K_ID || tok.kind == K_NUM || tok.kind == K_STR) { e = mk("", 0); next(); } else { die("unexpected %.*s", tok.len, tok.text); return 0; }
    while (is("(")) { Expr *c = mk("()", 1, e); for (next(); !is(")"); ) { if (c->nargs == MAXARGS) die("too many arguments"); c->arg[c->nargs++] = expr(1); if (!is(")")) want(","); } next(); e = c; }
    return e;
}
static int binop(void) { int i; if (tok.kind == K_PUNCT) for (i = 0; i < (int)(sizeof binops / sizeof *binops); i++) if (is(binops[i].op)) return i; return -1; }
static Expr *expr(int prec) { Expr *l = unary(); int b; while ((b = binop()) >= 0 && binops[b].prec >= prec) { next(); l = mk(binops[b].op, 2, l, expr(binops[b].prec + !binops[b].right)); } return l; }
static void show(const Expr *e) { int i; if (!e->nargs) { printf("%.*s", e->tok.len, e->tok.text); return; } printf("(%s", e->op); for (i = 0; i < e->nargs; i++) { putchar(' '); show(e->arg[i]); } putchar(')'); }
static void stmt(int depth)
{
    printf("%*s", depth * 2, "");
    if (is("{")) { puts("{"); for (next(); !is("}"); ) { if (tok.kind == K_END) die("unclosed block"); stmt(depth + 1); } next(); printf("%*s}\n", depth * 2, ""); return; }
    if (is("if") || is("while")) { printf("%.*s ", tok.len, tok.text); next(); want("("); show(expr(1)); want(")"); putchar('\n'); stmt(depth + 1); if (is("else")) { next(); printf("%*selse\n", depth * 2, ""); stmt(depth + 1); } return; }
    if (is("return") || is("let")) { printf("%.*s ", tok.len, tok.text); next(); }
    show(expr(1)); want(";"); putchar('\n');
}
int main(void)
{
    cur = "# sample\nlet x = 1 + 2 * 3 - -4;\nlet y = (1 + 2) * 0x1F % 7;\nif (x == y && !done(x, y) || x <= 3) { print(\"a \\\"b\\\" c\", x - 1 - 1); }\nelse while (x > 0) x = y = x - 1;\n{ a = f(g(1)(2), 3, h()); { } return a / b / c != 0; }\nlet broken = (1 + ;\n";
    for (next(); tok.kind != K_END; ) stmt(0);
    return 0;
}
