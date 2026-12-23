/* A small stack machine with an assembler, and programs for it. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define OPCODES(X) \
    X(HALT, 0) X(PUSH, 1) X(POP, 0) X(DUP, 0) X(SWAP, 0) X(OVER, 0) \
    X(ADD, 0) X(SUB, 0) X(MUL, 0) X(DIV, 0) X(MOD, 0) X(LT, 0) X(EQ, 0) \
    X(JMP, 1) X(JZ, 1) X(CALL, 1) X(RET, 0) X(LOAD, 1) X(STORE, 1) X(PRINT, 0) X(PUTC, 0)

enum opcode {
#define X(name, args) OP_##name,
    OPCODES(X)
#undef X
    OP_COUNT
};

static const struct {
    const char *name;
    unsigned char args;
} info[OP_COUNT] = {
#define X(name, args) { #name, args },
    OPCODES(X)
#undef X
};

typedef struct vm {
    long stack[256];
    long *sp;
    int calls[64];
    int depth;
    long mem[16];
    const int *code;
    int pc;
    unsigned long steps;
} VM;

struct label { char name[12]; int addr; };

static int find_op(const char *w)
{
    int i;
    for (i = 0; i < OP_COUNT; i++)
        if (strcmp(info[i].name, w) == 0)
            return i;
    return -1;
}

static int assemble(const char *src, int *code, int max)
{
    struct label labels[16];
    int nlabels = 0, pass, n = 0, i;
    for (pass = 0; pass < 2; pass++) {
        const char *p = src;
        char w[12];
        int len, op;
        n = 0;
        while (sscanf(p, "%11s%n", w, &len) == 1) {
            p += len;
            if (w[strlen(w) - 1] == ':') {
                if (pass == 0) {
                    w[strlen(w) - 1] = '\0';
                    strcpy(labels[nlabels].name, w);
                    labels[nlabels++].addr = n;
                }
                continue;
            }
            if (n >= max)
                return -1;
            if ((op = find_op(w)) >= 0) {
                code[n++] = op;
                continue;
            }
            if (*w == '@') {
                code[n] = -1;
                for (i = 0; i < nlabels; i++)
                    if (!strcmp(labels[i].name, w + 1))
                        code[n] = labels[i].addr;
                if (pass == 1 && code[n] < 0) {
                    printf("undefined label %s\n", w);
                    return -1;
                }
                n++;
            } else
                code[n++] = atoi(w);
        }
    }
    return n;
}

static void list(const int *code, int n)
{
    int i = 0;
    while (i < n) {
        printf("%3d %s", i, info[code[i]].name);
        if (info[code[i]].args)
            printf(" %d", code[i + 1]);
        putchar('\n');
        i += 1 + info[code[i]].args;
    }
}

#define BINARY(op) vm->sp--, vm->sp[-1] = vm->sp[-1] op vm->sp[0]

static int run(VM *vm, const int *code)
{
    vm->sp = vm->stack;
    vm->pc = vm->depth = 0;
    vm->steps = 0;
    vm->code = code;
    for (;;) {
        int op = vm->code[vm->pc++];
        vm->steps++;
        switch ((enum opcode)op) {
        case OP_HALT: return (int)(vm->sp - vm->stack);
        case OP_PUSH: *vm->sp++ = vm->code[vm->pc++]; break;
        case OP_POP: vm->sp--; break;
        case OP_DUP: vm->sp[0] = vm->sp[-1]; vm->sp++; break;
        case OP_SWAP: {
            long t = vm->sp[-1];
            vm->sp[-1] = vm->sp[-2];
            vm->sp[-2] = t;
            break;
        }
        case OP_OVER: *vm->sp = vm->sp[-2]; ++vm->sp; break;
        case OP_ADD: BINARY(+); break;
        case OP_SUB: BINARY(-); break;
        case OP_MUL: BINARY(*); break;
        case OP_DIV: BINARY(/); break;
        case OP_MOD: BINARY(%); break;
        case OP_LT: BINARY(<); break;
        case OP_EQ: BINARY(==); break;
        case OP_JMP: vm->pc = vm->code[vm->pc]; break;
        case OP_JZ: vm->pc = *--vm->sp ? vm->pc + 1 : vm->code[vm->pc]; break;
        case OP_CALL: vm->calls[vm->depth++] = vm->pc + 1; vm->pc = vm->code[vm->pc]; break;
        case OP_RET: vm->pc = vm->calls[--vm->depth]; break;
        case OP_LOAD: *vm->sp++ = vm->mem[vm->code[vm->pc++]]; break;
        case OP_STORE: vm->mem[vm->code[vm->pc++]] = *--vm->sp; break;
        case OP_PRINT: printf("%ld ", *--vm->sp); break;
        case OP_PUTC: putchar((int)*--vm->sp); break;
        default: return -1;
        }
    }
}

static const char factorial[] =
    "PUSH 12 CALL @fact PRINT PUSH 10 PUTC HALT "
    "fact: DUP PUSH 2 LT JZ @rec POP PUSH 1 RET "
    "rec: DUP PUSH 1 SUB CALL @fact MUL RET";

static const char primes[] =
    "PUSH 2 STORE 0 "
    "next: LOAD 0 PUSH 50 LT JZ @done PUSH 2 STORE 1 "
    "try: LOAD 1 DUP MUL LOAD 0 SWAP LT JZ @maybe "
    "PUSH 1 JMP @yes "
    "maybe: LOAD 0 LOAD 1 MOD JZ @no LOAD 1 PUSH 1 ADD STORE 1 JMP @try "
    "yes: POP LOAD 0 PRINT "
    "no: LOAD 0 PUSH 1 ADD STORE 0 JMP @next "
    "done: PUSH 10 PUTC HALT";

int main(void)
{
    static VM vm;
    int code[200], n, r;
    n = assemble(factorial, code, 200);
    list(code, n);
    r = run(&vm, code);
    printf("depth %d steps %lu\n", r, vm.steps);
    n = assemble(primes, code, 200);
    r = run(&vm, code);
    printf("size %d depth %d steps %lu\n", n, r, vm.steps);
    printf("%d\n", assemble("JMP @nowhere", code, 200));
    return 0;
}
