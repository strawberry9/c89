/* A recursive descent calculator with variables and functions. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <math.h>
#include <setjmp.h>

enum token { T_EOF, T_NUM, T_NAME, T_ASSIGN, T_OP };

struct lexer {
    const char *src;
    enum token kind;
    int op;
    double num;
    char name[16];
};

struct var {
    char name[16];
    double value;
    struct var *next;
};

static const struct func {
    const char *name;
    double (*fn)(double);
} funcs[] = {
    { "sqrt", sqrt }, { "abs", fabs }, { "floor", floor }, { NULL, NULL }
};

static struct lexer lx;
static struct var *vars;
static jmp_buf on_error;
static const char *message;

static void error(const char *msg)
{
    message = msg;
    longjmp(on_error, 1);
}

static void advance(void)
{
    while (isspace((unsigned char)*lx.src))
        lx.src++;
    if (*lx.src == '\0') {
        lx.kind = T_EOF;
    } else if (isdigit((unsigned char)*lx.src) || *lx.src == '.') {
        char *end;
        lx.num = strtod(lx.src, &end);
        lx.src = end;
        lx.kind = T_NUM;
    } else if (isalpha((unsigned char)*lx.src)) {
        size_t n = 0;
        while (isalnum((unsigned char)*lx.src)) {
            if (n + 1 < sizeof lx.name)
                lx.name[n++] = *lx.src;
            lx.src++;
        }
        lx.name[n] = '\0';
        lx.kind = T_NAME;
    } else {
        lx.op = *lx.src++;
        lx.kind = lx.op == '=' ? T_ASSIGN : T_OP;
    }
}

static int accept(int op)
{
    if (lx.kind == T_OP && lx.op == op) {
        advance();
        return 1;
    }
    return 0;
}

static struct var *lookup(const char *name, int create)
{
    struct var **pp, *v;
    for (pp = &vars; (v = *pp) != NULL; pp = &v->next)
        if (strcmp(v->name, name) == 0)
            return v;
    if (!create)
        return NULL;
    v = malloc(sizeof *v);
    strcpy(v->name, name);
    v->value = 0;
    v->next = NULL;
    *pp = v;
    return v;
}

static double expr(void);

static double primary(void)
{
    double v;
    if (lx.kind == T_NUM) {
        v = lx.num;
        advance();
        return v;
    }
    if (lx.kind == T_NAME) {
        char name[16];
        const struct func *f;
        struct var *var;
        strcpy(name, lx.name);
        advance();
        if (accept('(')) {
            v = expr();
            if (!accept(')'))
                error("expected )");
            for (f = funcs; f->name; f++)
                if (!strcmp(f->name, name))
                    return f->fn(v);
            error("unknown function");
        }
        if (!(var = lookup(name, 0)))
            error("undefined variable");
        return var->value;
    }
    if (accept('(')) {
        v = expr();
        if (!accept(')'))
            error("expected )");
        return v;
    }
    if (accept('-'))
        return -primary();
    error("syntax error");
    return 0;
}

static double power(void)
{
    double base = primary();
    if (accept('^'))
        return pow(base, power());
    return base;
}

static double term(void)
{
    double v = power();
    for (;;) {
        if (accept('*')) {
            v *= power();
        } else if (accept('/')) {
            double d = power();
            if (d == 0)
                error("division by zero");
            v /= d;
        } else if (accept('%')) {
            v = fmod(v, power());
        } else {
            return v;
        }
    }
}

static double expr(void)
{
    double v = term();
    for (;;) {
        if (accept('+'))
            v += term();
        else if (accept('-'))
            v -= term();
        else
            return v;
    }
}

static void statement(const char *text)
{
    struct lexer save;
    double v;
    if (setjmp(on_error)) {
        printf("%-24s error: %s\n", text, message);
        return;
    }
    lx.src = text;
    advance();
    if (lx.kind == T_NAME) {
        save = lx;
        advance();
        if (lx.kind == T_ASSIGN) {
            advance();
            v = expr();
            lookup(save.name, 1)->value = v;
            printf("%-24s %s := %g\n", text, save.name, v);
            return;
        }
        lx = save;
    }
    v = expr();
    if (lx.kind != T_EOF)
        error("trailing input");
    printf("%-24s %.10g\n", text, v);
}

int main(void)
{
    static const char *const script[] = {
        "1 + 2 * 3", "(1 + 2) * 3", "2 ^ 3 ^ 2", "-2 ^ 2", "10 / 4 - 1", "x = 5",
        "y = x * x + 0.5", "x * y", "sqrt(y - 0.5)", "abs(-3) + floor(2.7)", "17 % 5",
        "1 / 0", "(1 + 2", "foo + 1", "bar(1)", "1 2", "x = x + 1", "x", "* 3", "((((7))))",
        "1.5e3 + .5"
    };
    unsigned i;
    struct var *v, *next;
    for (i = 0; i < sizeof script / sizeof script[0]; i++)
        statement(script[i]);
    for (v = vars; v; v = next) {
        next = v->next;
        printf("%s=%g\n", v->name, v->value);
        free(v);
    }
    return 0;
}
