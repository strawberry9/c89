/* main.c - command line driver */
#include <stdlib.h>
#include <string.h>
#include "cc.h"

#ifndef INCLUDE_DIR
#define INCLUDE_DIR "/usr/local/lib/c89/include"
#endif
#ifndef LIBRARY_DIR
#define LIBRARY_DIR "/usr/local/lib/c89"
#endif
/* only for -glibc */
#ifndef CRT_DIR
#define CRT_DIR "/usr/lib/x86_64-linux-gnu"
#endif
#ifndef DYNAMIC_LINKER
#define DYNAMIC_LINKER "/lib64/ld-linux-x86-64.so.2"
#endif

typedef struct Args {
    const char **v;
    int n;
} Args;

static Args defines;          /* -D and -U, with the letter kept */
static Args temps;
static int use_glibc;
static const char *partial;   /* output file not yet complete */

static void add_arg(Args *a, const char *s)
{
    const char **v;

    if (a->n % 32 == 0) {
        v = xalloc((size_t)(a->n + 32) * sizeof *v);
        if (a->n)
            memcpy(v, a->v, (size_t)a->n * sizeof *v);
        a->v = v;
    }
    a->v[a->n++] = s;
}

static void usage(FILE *f)
{
    fprintf(f, "usage: c89 [-E | -S | -c] [-o file] [-Idir] [-Dname[=value]]"
            " [-Uname]\n           [-w] [-O0] [-Ldir] [-lname] [-glibc] file...\n");
}

static void remove_temps(void)
{
    int i;

    for (i = 0; i < temps.n; i++)
        remove(temps.v[i]);
    if (partial && strncmp(partial, "/dev/", 5) != 0)
        remove(partial);
}

static const char *concat(const char *a, const char *b)
{
    char *p;

    p = xalloc(strlen(a) + strlen(b) + 1);
    strcpy(p, a);
    strcat(p, b);
    return p;
}

/* The file name without directories, its suffix replaced. */
static const char *with_suffix(const char *path, const char *suffix)
{
    const char *p;
    char *q, *dot;

    p = strrchr(path, '/');
    p = p ? p + 1 : path;
    q = xalloc(strlen(p) + strlen(suffix) + 1);
    strcpy(q, p);
    dot = strrchr(q, '.');
    if (dot)
        *dot = 0;
    strcat(q, suffix);
    return q;
}

static int has_suffix(const char *s, const char *suffix)
{
    size_t n, k;

    n = strlen(s);
    k = strlen(suffix);
    return n > k && strcmp(s + n - k, suffix) == 0;
}

/* Append s to a shell command, quoted. */
void shell_quote(Buf *b, const char *s)
{
    buf_puts(b, " '");
    for (; *s; s++)
        if (*s == '\'')
            buf_puts(b, "'\\''");
        else
            buf_putc(b, *s);
    buf_putc(b, '\'');
}

/* Write a whole file; path may be NULL for standard output. */
static void write_buf(const char *path, const Buf *b)
{
    FILE *f;

    f = path ? fopen(path, "wb") : stdout;
    if (!f)
        die("cannot write '%s'", path);
    partial = path;
    if (b->len)
        fwrite(b->p, 1, b->len, f);
    if (ferror(f) | (path ? fclose(f) : fflush(f)))
        die("error writing '%s'", path ? path : "standard output");
    partial = NULL;
}

static Token *read_source(const char *in)
{
    Token *t;
    int i;

    reset_names();
    pp_init();
    for (i = 0; i < defines.n; i++)
        if (defines.v[i][0] == 'D')
            pp_define(defines.v[i] + 1);
        else
            pp_undef(defines.v[i] + 1);
    t = preprocess(in);
    if (error_count)
        exit(EXIT_FAILURE);
    return t;
}

static void preprocess_only(const char *in, const char *output)
{
    FILE *f;
    Token *t;

    t = read_source(in);
    f = output ? fopen(output, "w") : stdout;
    if (!f)
        die("cannot write '%s'", output);
    partial = output;
    pp_print(t, f);
    if (ferror(f) | (output ? fclose(f) : fflush(f)))
        die("error writing '%s'", output ? output : "standard output");
    partial = NULL;
}

/* Compile a C file to assembly text. */
static void compile(const char *in, Buf *text)
{
    Token *t;

    t = read_source(in);
    gen_begin(text);
    parse_unit(t);
    if (error_count)
        exit(EXIT_FAILURE);
    gen_end();
    buf_putc(text, 0);
    text->len--;
}

/* Turn a .c or .s file into an object. */
static void make_object(const char *in, Buf *obj)
{
    Buf text;

    memset(&text, 0, sizeof text);
    memset(obj, 0, sizeof *obj);
    if (has_suffix(in, ".c")) {
        compile(in, &text);
    } else {
        text.p = read_file(in, &text.len);
        if (!text.p)
            die("cannot read '%s'", in);
    }
    assemble(in, text.p, obj);
    free(text.p);
}

/* ---- linking with our own library ---- */

static void add_library(const char *path)
{
    char *data;
    size_t len;

    data = read_file(path, &len);
    if (!data)
        die("cannot read '%s'", path);
    link_input(path, data, len);
}

/* Find lib<name>.a in the -L directories. */
static void find_library(const char *name, const Args *dirs)
{
    int i;
    size_t len;
    const char *path;
    char *data;

    if (strcmp(name, "m") == 0 || strcmp(name, "c") == 0)
        return;                       /* part of our library */
    for (i = 0; i < dirs->n; i++) {
        path = concat(concat(concat(dirs->v[i], "/lib"), name), ".a");
        data = read_file(path, &len);
        if (data) {
            link_input(path, data, len);
            return;
        }
    }
    die("cannot find lib%s.a", name);
}

static void link_own(const Args *inputs, const char *output)
{
    Args dirs;
    Buf obj;
    const char *in;
    int i;

    memset(&dirs, 0, sizeof dirs);
    add_library(LIBRARY_DIR "/start.o");
    for (i = 0; i < inputs->n; i++) {
        in = inputs->v[i];
        if (in[0] == '-' && in[1] == 'L') {
            add_arg(&dirs, in + 2);
        } else if (in[0] == '-' && in[1] == 'l') {
            continue;
        } else if (has_suffix(in, ".c") || has_suffix(in, ".s")) {
            make_object(in, &obj);
            link_input(in, obj.p, obj.len);
        } else if (!has_suffix(in, ".a")) {
            add_library(in);
        }
    }
    /* libraries last, whatever their place in the command */
    for (i = 0; i < inputs->n; i++) {
        in = inputs->v[i];
        if (in[0] == '-' && in[1] == 'l')
            find_library(in + 2, &dirs);
        else if (in[0] != '-' && has_suffix(in, ".a"))
            add_library(in);
    }
    add_library(LIBRARY_DIR "/libc89.a");
    link_output(output);
}

/* ---- linking with glibc, which takes the system's ld ---- */

static const char *temp_object(const char *base, int i, const Buf *obj)
{
    char num[32];
    const char *path;

    sprintf(num, ".tmp%d.o", i);
    path = concat(base, num);
    add_arg(&temps, path);
    write_buf(path, obj);
    return path;
}

static void link_glibc(const Args *inputs, const char *output)
{
    /* libc's atexit refers to this object, which gcc's crtbegin.o would
     * otherwise provide */
    static char start[] = ".bss\n.hidden __dso_handle\n"
        ".globl __dso_handle\n.align 8\n__dso_handle: .zero 8\n"
        ".section .note.GNU-stack,\"\",@progbits\n";
    Buf cmd, obj;
    const char *in;
    int i;

    memset(&cmd, 0, sizeof cmd);
    buf_puts(&cmd, "ld -m elf_x86_64 -dynamic-linker " DYNAMIC_LINKER
             " -o");
    shell_quote(&cmd, output);
    buf_puts(&cmd, " " CRT_DIR "/crt1.o " CRT_DIR "/crti.o -L" CRT_DIR);
    memset(&obj, 0, sizeof obj);
    assemble("<start>", start, &obj);
    shell_quote(&cmd, temp_object(output, inputs->n, &obj));
    for (i = 0; i < inputs->n; i++) {
        in = inputs->v[i];
        if (has_suffix(in, ".c") || has_suffix(in, ".s")) {
            make_object(in, &obj);
            in = temp_object(output, i, &obj);
        }
        shell_quote(&cmd, in);
    }
    buf_puts(&cmd, " -lm -lc " CRT_DIR "/crtn.o");
    if (system(cmd.p) != 0)
        die("linker failed");
}

/* The argument of an option such as -Idir or -I dir. */
static const char *option_arg(int argc, char **argv, int *i)
{
    if (argv[*i][2])
        return argv[*i] + 2;
    if (*i + 1 >= argc)
        die("option '%s' needs an argument", argv[*i]);
    return argv[++*i];
}

int main(int argc, char **argv)
{
    Args inputs;
    Buf buf;
    const char *output, *in, *s;
    int i, mode, files;

    memset(&inputs, 0, sizeof inputs);
    output = NULL;
    mode = 0;
    files = 0;
    for (i = 1; i < argc; i++) {
        s = argv[i];
        if (strcmp(s, "-glibc") == 0) {
            use_glibc = 1;
            continue;
        }
        if (s[0] != '-' || !s[1]) {
            add_arg(&inputs, s);
            files++;
            continue;
        }
        switch (s[1]) {
        case 'E':
        case 'S':
        case 'c':
            if (s[2])
                die("unknown option '%s'", s);
            mode = s[1];
            break;
        case 'o': output = option_arg(argc, argv, &i); break;
        case 'I': pp_add_include(option_arg(argc, argv, &i)); break;
        case 'D':
            add_arg(&defines, concat("D", option_arg(argc, argv, &i)));
            break;
        case 'U':
            add_arg(&defines, concat("U", option_arg(argc, argv, &i)));
            break;
        case 'l':
        case 'L':
            add_arg(&inputs, concat(s[1] == 'l' ? "-l" : "-L",
                                    option_arg(argc, argv, &i)));
            break;
        case 'w': opt_warn = 0; break;
        case 'O': opt_level = strcmp(s, "-O0") != 0; break;
        case 'h': usage(stdout); return 0;
        default: die("unknown option '%s'", s);
        }
    }
    if (files == 0) {
        usage(stderr);
        return EXIT_FAILURE;
    }
    if (output && mode && files > 1)
        die("-o with -%c and several files", mode);
    pp_add_include(INCLUDE_DIR);
    lex_init();
    atexit(remove_temps);
    if (!mode) {
        if (!output)
            output = "a.out";
        if (use_glibc)
            link_glibc(&inputs, output);
        else
            link_own(&inputs, output);
        return 0;
    }
    for (i = 0; i < inputs.n; i++) {
        in = inputs.v[i];
        if (in[0] == '-' && in[1])
            continue;
        if (mode == 'E') {
            preprocess_only(in, output);
        } else if (mode == 'S') {
            if (!has_suffix(in, ".c"))
                die("'%s' is not a C file", in);
            memset(&buf, 0, sizeof buf);
            compile(in, &buf);
            write_buf(output ? output : with_suffix(in, ".s"), &buf);
            free(buf.p);
        } else {
            if (!has_suffix(in, ".c") && !has_suffix(in, ".s"))
                die("'%s' is not a C or assembly file", in);
            make_object(in, &buf);
            write_buf(output ? output : with_suffix(in, ".o"), &buf);
            free(buf.p);
        }
    }
    return 0;
}
