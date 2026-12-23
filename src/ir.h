/* ir.h - the optimizer's intermediate representation.
 *
 * ir.c turns the tree of a function into basic blocks of simple
 * instructions, opt.c improves them in SSA form, and x86.c selects machine
 * instructions, allocates registers and prints assembly.
 *
 * Values are numbered.  1 to 16 are the general registers and 17 to 32 the
 * SSE registers, which only appear after instruction selection (and in
 * lists of arguments and results); from NHARD on they are virtual.  Integers
 * narrower than int are held extended to 32 bits; the upper half of a
 * register that holds an I32 is garbage. */
#ifndef IR_H
#define IR_H

#include "cc.h"

enum { I32, I64, F32, F64, F80 };

enum {
    RAX = 1, RCX, RDX, RBX, RSP, RBP, RSI, RDI,
    R8, R9, R10, R11, R12, R13, R14, R15,
    XMM0, NHARD = XMM0 + 16
};

enum {
    /* constants; these are not in any block */
    O_ICONST,                 /* imm; that of an I32 is sign-extended */
    O_FCONST,                 /* fnum */
    O_SLOT,                   /* address of a stack slot + imm */
    O_SYM,                    /* address of sym + imm */
    O_ARGA,                   /* address of incoming stack arguments + imm */
    O_OUTA,                   /* address of outgoing stack arguments + imm */
    /* values */
    O_PHI, O_COPY, O_PARAM,   /* PARAM: imm is the hard register */
    O_LOAD,                   /* from a + disp, memory type mt */
    O_ADD, O_SUB, O_MUL, O_AND, O_OR, O_XOR, O_SHL, O_SHR, O_SAR,
    O_DIV, O_MOD, O_UDIV, O_UMOD, O_MULHS, O_MULHU,
    O_NEG, O_NOT,
    O_SEXT8, O_ZEXT8, O_SEXT16, O_ZEXT16,     /* any integer to I32 */
    O_SEXT32, O_ZEXT32, O_TRUNC,
    O_FADD, O_FSUB, O_FMUL, O_FDIV, O_FNEG,
    O_I2F, O_F2I, O_F2F,      /* signed; F2I truncates to I64 */
    O_BITS,                   /* the same 64 bits as an I64 or F64 */
    O_SQRT,                   /* of an F64 */
    O_SET,                    /* a cc b, as an I32 */
    /* effects */
    O_STORE,                  /* b to a + disp */
    O_MEMCPY,                 /* imm bytes from b to a */
    O_CALL,
    O_VASAVE,                 /* store the argument registers at a */
    /* ends of blocks */
    O_JMP, O_CBR,             /* to t; to t if a cc b, else to f */
    O_JTAB,                   /* to targets[a] */
    O_RET,
    /* only after instruction selection */
    O_LEA, O_MULI, O_DIVX, O_UDIVX, O_MULHSX, O_MULHUX, O_REPMOVS,
    O_FCMP, O_MOVMASK, O_USE
};

/* Conditions.  Type tells floating comparisons apart; for these only LT, LE,
 * EQ and NE are used, because the others are not their negations. */
enum {
    CC_EQ, CC_NE, CC_LT, CC_GE, CC_LE, CC_GT, CC_ULT, CC_UGE, CC_ULE, CC_UGT
};

/* Memory types are T_SCHAR, T_UCHAR, T_SHORT, T_USHORT, T_INT, T_LONG,
 * T_FLOAT, T_DOUBLE, T_LDOUBLE, and after selection T_UINT (a zero-extending
 * load) and M_16 (16 bytes through an SSE register). */
enum { M_16 = 100 };

/* what a memory operand is relative to, besides registers */
enum { MK_NONE, MK_REG, MK_SYM, MK_SLOT, MK_ARG, MK_OUT, MK_CONST };

typedef struct Ins Ins;
typedef struct Block Block;
typedef struct Call Call;
typedef struct Slot Slot;
typedef struct Fn Fn;

struct Ins {
    int op, ty;               /* of the result, or of what is compared */
    int cc;
    int mt, vol;
    int dst, a, b;
    long disp;
    long imm;
    long double fnum;
    Sym *sym;
    int slot;
    int nargs;                /* PHI: values and the blocks they come from */
    int *args;
    Block **from;
    Call *call;               /* CALL, RET */
    Block *t, *f, **targets;
    int ntargets;
    int mark;
    Ins *prev, *next;
    Block *block;             /* NULL for constants */
    /* machine instructions only */
    int mk;                   /* memory operand: MK_* */
    int base, index, scale;
    int bimm;                 /* b is the constant imm */
    int bmem;                 /* 1: b is in memory; 2: dst and a are */
    int tied;                 /* a is dst */
    Ins *xa, *xb;             /* x87 operands computed on the spot */
    int ver, nregs, need;     /* of such operands */
};

struct Block {
    int id;                   /* index in fn->block, in reverse postorder */
    Ins *first, *last;
    int npred;
    Block **pred;
    Block *idom;
    int pre, post;            /* position in the dominator tree */
    int depth;                /* of loops */
    int reached;
    Block *kid, *sibling;     /* dominator tree */
    int nfront;               /* dominance frontier */
    Block **front;
    int nmem;                 /* known memory contents at the end */
    struct MemVal *mem;
    unsigned long *in, *out, *use, *def;
};

/* Arguments of a call and its results, or the values a RET returns. */
struct Call {
    Sym *fn;                  /* or NULL and the pointer is Ins.a */
    int nargs;
    int *arg, *hard;
    int nres;
    int res[2], reshard[2];
    int nfp;                  /* SSE arguments for %al, or -1 */
    int f80;                  /* result or returned value on the x87 */
    long stack;               /* bytes of stack arguments */
};

struct Slot {
    long size;
    int align;
    long offset;
    int used;
};

struct Fn {
    Func *src;
    Block *entry, **block;
    int nblocks, blocks_cap;
    int nvregs, vregs_cap;
    int *type;                /* of each vreg */
    Ins **def;                /* its only definition, or NULL */
    char *var;                /* assigned more than once: not yet SSA */
    Slot *slot;               /* from 1 */
    int nslots, slots_cap;
    Ins *pool[256];
    struct Chunk *chunks;     /* memory */
    size_t left;
    long outgoing;            /* room for stack arguments */
    int ncode;
    int no_inline;
};

/* ---- ir.c ---- */

extern Fn *fn;                /* the function being worked on */

void *ir_alloc(size_t n);
int new_vreg(int ty);
int new_slot(long size, int align);
Block *new_block(void);
Ins *new_ins(int op, int ty, int dst, int a, int b);
void append(Block *b, Ins *i);
void insert_before(Ins *at, Ins *i);
void remove_ins(Ins *i);
int constant_value(int op, int ty, Sym *sym, int slot, long imm,
                   long double fnum);
int iconst(int ty, long v);
int fconst(int ty, long double v);
int *use_of(Ins *i, int k);           /* &a, &b, then args; NULL at the end */
int mem_size(int mt);
int compile_function(Func *f);        /* 0: the simple generator must do it */

/* ---- opt.c ---- */

void optimize(void);
void find_order(void);                /* reverse postorder and preds */
void find_loops(void);
int swap_cc(int cc);
int invert_cc(int cc);

/* ---- x86.c ---- */

int generate(void);                   /* 0 if it ran out of registers */
void generate_literals(void);

/* ---- gen.c ---- */

enum { C_NONE, C_INT, C_SSE, C_X87, C_MEM };

typedef struct ArgLoc {
    int cls[2];
    int n;                    /* registers, or 0 for the stack */
    long off;                 /* in the stack argument area */
} ArgLoc;

typedef struct ArgState {
    int gp, fp;
    long stack;
} ArgState;

int classify(const Type *t, int *cls, int *gp, int *fp);
void locate(const Type *t, ArgState *st, ArgLoc *loc);
int returns_in_memory(const Type *t);
void emit(const char *fmt, ...);      /* %s %c %d %u %ld %+ld %lu %% */
void emit_line(const char *fmt, ...);
void emit_label(int l);
void function_header(Sym *s);
void function_end(Sym *s);
void mention(Sym *s);                 /* s is needed by this function */

#endif
