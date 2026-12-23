/* cc.h - shared declarations for the c89 compiler.
 *
 * Pipeline:  lex.c (phases 1-3) -> pp.c (phase 4) -> parse.c + expr.c
 * (phases 5-7, building a typed and constant-folded tree) -> ir.c, opt.c
 * and x86.c, or gen.c without optimization (x86-64 System V assembly) ->
 * as.c -> ld.c.  main.c drives them.
 *
 * The host must have a 64-bit long, like the target.
 */
#ifndef CC_H
#define CC_H

#include <stddef.h>
#include <stdio.h>

typedef struct Name Name;
typedef struct Token Token;
typedef struct Type Type;
typedef struct Record Record;
typedef struct Member Member;
typedef struct Param Param;
typedef struct Sym Sym;
typedef struct Binding Binding;
typedef struct Node Node;
typedef struct Reloc Reloc;
typedef struct Data Data;
typedef struct Func Func;

/* ---- util.c ---- */

/* An interned spelling.  Identical spellings share one Name, so names are
 * compared by address; symbol, tag and macro lookups are field accesses. */
struct Name {
    char *s;
    int len;
    unsigned hash;
    Name *next;
    int keyword;              /* K_* or 0 */
    int punct;                /* P_* or 0 */
    struct Macro *macro;
    Binding *ident;           /* innermost ordinary identifier */
    Binding *tag;             /* innermost tag */
    Sym *linked;              /* object/function with linkage */
    struct AsmOp *op;         /* instruction */
    struct AsmSym *asym;      /* symbol of the current assembly */
    struct LinkSym *lsym;     /* symbol of the link */
};

typedef struct Buf {
    char *p;
    size_t len, cap;
} Buf;

void *xalloc(size_t n);       /* zeroed, never freed */
void buf_putc(Buf *b, int c);
void buf_puts(Buf *b, const char *s);
void buf_put(Buf *b, const char *s, size_t n);
Name *intern(const char *s, size_t n);
Name *intern_str(const char *s);
void reset_names(void);

extern int error_count;
extern int opt_warn;
void error_at(const Token *t, const char *fmt, ...);
void fatal_at(const Token *t, const char *fmt, ...);
void warn_at(const Token *t, const char *fmt, ...);
void die(const char *fmt, ...);

/* ---- lex.c ---- */

enum { TK_EOF, TK_IDENT, TK_NUM, TK_CHAR, TK_STR, TK_PUNCT, TK_OTHER };

struct Token {
    int kind;
    int id;                   /* P_* for punctuators, K_* for keywords */
    Name *name;               /* spelling */
    Token *next;
    const char *file;
    int line;
    char bol;                 /* first on its line */
    char space;               /* white space before: 2 if \v or \f, else 1 */
    struct Hide *hide;        /* macros not to be expanded again */
};

enum {
    P_NONE = 256,
    P_LBRACK, P_RBRACK, P_LPAREN, P_RPAREN, P_LBRACE, P_RBRACE,
    P_DOT, P_ARROW, P_INC, P_DEC, P_AND, P_STAR, P_PLUS, P_MINUS,
    P_TILDE, P_NOT, P_SLASH, P_PERCENT, P_SHL, P_SHR, P_LT, P_GT,
    P_LE, P_GE, P_EQ, P_NE, P_XOR, P_OR, P_ANDAND, P_OROR, P_QUEST,
    P_COLON, P_SEMI, P_ELLIPSIS, P_ASSIGN, P_MULEQ, P_DIVEQ, P_MODEQ,
    P_ADDEQ, P_SUBEQ, P_SHLEQ, P_SHREQ, P_ANDEQ, P_XOREQ, P_OREQ,
    P_COMMA, P_HASH, P_HASHHASH,

    K_AUTO, K_BREAK, K_CASE, K_CHAR, K_CONST, K_CONTINUE, K_DEFAULT,
    K_DO, K_DOUBLE, K_ELSE, K_ENUM, K_EXTERN, K_FLOAT, K_FOR, K_GOTO,
    K_IF, K_INT, K_LONG, K_REGISTER, K_RETURN, K_SHORT, K_SIGNED,
    K_SIZEOF, K_STATIC, K_STRUCT, K_SWITCH, K_TYPEDEF, K_UNION,
    K_UNSIGNED, K_VOID, K_VOLATILE, K_WHILE,
    K_VA_START, K_VA_ARG, K_VA_END, K_HUGE_VAL
};

void lex_init(void);
Token *lex_buffer(const char *file, const char *src, size_t len);
char *read_file(const char *path, size_t *len);   /* NULL if unreadable */
int int_literal(const Token *t, unsigned long *v, int as_long); /* T_* */
unsigned long char_escape(const char **s, const Token *t, int wide);
long char_literal(const Token *t);    /* value; type is int */

/* ---- pp.c ---- */

void pp_init(void);
void pp_add_include(const char *dir);
void pp_define(const char *arg);      /* name or name=value */
void pp_undef(const char *name);
Token *preprocess(const char *path);
void pp_print(Token *t, FILE *out);

/* ---- type.c ---- */

enum {
    T_VOID, T_CHAR, T_SCHAR, T_UCHAR, T_SHORT, T_USHORT, T_INT, T_UINT,
    T_LONG, T_ULONG, T_FLOAT, T_DOUBLE, T_LDOUBLE,
    T_PTR, T_ARRAY, T_FUNC, T_STRUCT, T_UNION
};

enum { Q_CONST = 1, Q_VOLATILE = 2 };

struct Type {
    int kind;
    int quals;
    Type *base;               /* pointee, element or return type */
    long len;                 /* array length, -1 if unknown */
    Param *params;
    int variadic;
    int oldstyle;             /* function without a prototype */
    int olddef;               /* ... that came from a definition */
    Record *rec;
    Binding *scope;           /* names declared in the parameter list */
};

struct Param {
    Name *name;
    Type *type;
    Token *tok;
    int is_register;
    Param *next;
};

struct Record {
    Name *tag;
    int complete;
    long size;
    int align;
    int has_const;            /* some member is const, recursively */
    Member *members;
};

struct Member {
    Name *name;               /* NULL for unnamed bit-fields */
    Type *type;
    long offset;
    int is_bits;
    int bit_off, bit_width;   /* within the int at offset */
    Member *next;
};

extern Type *ty_void, *ty_char, *ty_int, *ty_uint, *ty_long, *ty_ulong;
extern Type *ty_float, *ty_double, *ty_ldouble, *ty_wchar;
extern Type *ty_basic[T_LDOUBLE + 1];

Type *new_type(int kind, Type *base);
Type *ptr_to(Type *t);
Type *array_of(Type *t, long len);
Type *qualified(Type *t, int quals);
Type *unqual(Type *t);
long type_size(const Type *t);
int type_align(const Type *t);
int is_integer(const Type *t);
int is_unsigned(const Type *t);
int is_floating(const Type *t);
int is_arith(const Type *t);
int is_scalar(const Type *t);
int is_record(const Type *t);
int is_complete(const Type *t);
int compatible(Type *a, Type *b);     /* top-level qualifiers count */
Type *composite(Type *a, Type *b);
Type *promoted(Type *t);
Type *arg_promoted(Type *t);
const char *type_name(Type *t);

/* ---- tree ---- */

enum { S_VAR, S_FUNC, S_TYPEDEF, S_ENUMCONST };

struct Sym {
    int kind;
    Name *name;
    Type *type;
    const char *label;        /* assembler name when static storage */
    int is_static;            /* internal linkage or static local */
    int vreg;                 /* ir.c: its address, when local */
    struct Fn *code;          /* ir.c: function that can be inlined */
    int needed;               /* gen.c: something refers to it */
    int has_linkage;
    int is_register;
    int is_local;             /* lives in the frame at offset */
    long offset;
    long value;               /* enumeration constant */
    int defined;              /* body or initializer seen */
    int tentative;
    int referenced;
    int is_string;
    Data *data;
    Token *tok;
    Sym *next;                /* list of all static-storage objects */
};

struct Binding {
    Name *name;
    int is_tag;
    int depth;
    Sym *sym;
    Type *tag_type;           /* struct, union, or ty_int for enum */
    int tag_kind;             /* K_STRUCT, K_UNION, K_ENUM */
    Binding *outer;           /* shadowed binding */
    Binding *next;            /* others in this scope */
};

struct Reloc {
    long offset;
    Sym *sym;
    long addend;
    Reloc *next;
};

/* Contents of an initialized static object. */
struct Data {
    char *p;
    long len, cap;
    Reloc *relocs;
};

enum {
    /* expressions */
    N_NUM, N_FNUM, N_VAR, N_MEMBER, N_DEREF, N_ADDR, N_CAST, N_NEG,
    N_BITNOT, N_NOT, N_MUL, N_DIV, N_MOD, N_ADD, N_SUB, N_SHL, N_SHR,
    N_LT, N_LE, N_EQ, N_NE, N_AND, N_XOR, N_OR, N_ANDAND, N_OROR,
    N_COND, N_COMMA, N_ASSIGN, N_CALL, N_VASTART, N_VAARG,
    /* statements */
    N_EXPR, N_BLOCK, N_IF, N_LOOP, N_SWITCH, N_LABEL, N_JUMP, N_RETURN
};

struct Node {
    int kind;
    Type *type;
    Token *tok;
    Node *a, *b, *c;          /* operands; N_COND, N_IF: a ? b : c;
                                 N_LOOP: for (; a; b) c */
    Node *next;               /* argument or statement list */
    Node *unused;             /* cheaper form when the value is unused */
    long num;                 /* N_NUM */
    long double fnum;         /* N_FNUM */
    Sym *sym;                 /* N_VAR, temporary of N_CALL/N_VAARG */
    Member *mem;              /* N_MEMBER */
    int label;                /* N_LABEL, N_JUMP target; N_SWITCH default */
    int brk, cont;            /* labels of loops and switches */
    int post;                 /* N_LOOP: test after the body */
    int overflow;             /* N_NUM, N_FNUM: folding overflowed */
    int effects;              /* ir.c: 1 has none, 2 has some */
    struct Case *cases;       /* N_SWITCH */
};

typedef struct Case {
    long value;
    int label;
    struct Case *next;
} Case;

struct Func {
    Sym *sym;
    Param *params;
    Sym **param_syms;
    int nparams;
    Node *body;
    long frame;               /* bytes of locals allocated so far */
};

/* ---- expr.c ---- */

extern Token *tok;            /* current token */
extern Func *cur_func;
extern int unevaluated;       /* inside sizeof */

Node *new_node(int kind, Type *type, Token *t);
Node *new_num(long v, Type *type, Token *t);
Node *new_var(Sym *s, Token *t);
Node *new_binary(int kind, Node *a, Node *b, Token *t);
Node *new_cast(Node *n, Type *type, Token *t);
Node *decay(Node *n);                 /* value of n, arrays to pointers */
Node *assign_conv(Node *n, Type *to, Token *t, const char *what);
Node *discard(Node *n);
Node *new_store(Node *lhs, Node *rhs, Token *t);  /* same types */
Node *condition(const char *what);    /* parse ( scalar expression ) */
Node *expression(void);
Node *assignment(void);
long const_int(const char *what);     /* parse a constant expression */
void check_overflow(Node *n);
int const_addr(Node *n, Sym **sym, long *off);
Type *string_type(Token *t, Data *d); /* consume adjacent literals */
Sym *new_static(Type *type, const char *stem);
long wrap(long v, const Type *t);

/* ---- parse.c ---- */

int accept(int id);
Token *expect(int id);
int is_typename(const Token *t);
Type *type_name_decl(void);
Sym *lookup(Name *n);
Sym *new_temp(Type *type);
Sym *implicit_function(Token *t);
int new_label(void);
void data_put(Data *d, long off, const char *p, long n);
void parse_unit(Token *t);
extern Sym *statics;          /* every object with static storage */

/* ---- gen.c ---- */

extern int opt_level;
void gen_begin(Buf *out);
void gen_function(Func *f);
void gen_end(void);

/* ---- as.c ---- */

void assemble(const char *file, char *text, Buf *out);

/* ---- main.c ---- */

void shell_quote(Buf *b, const char *s);

/* ---- ld.c ---- */

void link_input(const char *name, char *data, size_t len);
void link_library(const char *name, char *data, size_t len);
void link_output(const char *path);

#endif
