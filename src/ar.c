/* ar.c - make a static library that ld can search.
 *
 * usage: c89-ar library.a object.o...
 *
 * Writes the common System V archive format: a symbol index, long names,
 * then the members.  Only little-endian ELF64 objects are understood. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct Object {
    const char *name;
    unsigned char *data;
    long size;
    long offset;              /* of the member header in the archive */
    long long_name;           /* offset in the name table, or -1 */
} Object;

typedef struct Text {
    char *p;
    long len, cap;
} Text;

static void die(const char *what, const char *name)
{
    fprintf(stderr, "c89-ar: %s: %s\n", name, what);
    exit(EXIT_FAILURE);
}

static void add(Text *t, const void *p, long n)
{
    if (t->len + n > t->cap) {
        t->cap = (t->len + n) * 2;
        t->p = t->p ? realloc(t->p, (size_t)t->cap)
            : malloc((size_t)t->cap);
        if (!t->p)
            die("out of memory", "c89-ar");
    }
    memcpy(t->p + t->len, p, (size_t)n);
    t->len += n;
}

static void read_object(Object *o)
{
    FILE *f;

    f = fopen(o->name, "rb");
    if (!f)
        die("cannot open", o->name);
    fseek(f, 0, SEEK_END);
    o->size = ftell(f);
    rewind(f);
    o->data = malloc((size_t)o->size + 1);
    if (!o->data || fread(o->data, 1, (size_t)o->size, f) != (size_t)o->size)
        die("cannot read", o->name);
    fclose(f);
}

static unsigned long get(const Object *o, unsigned long at, int n)
{
    unsigned long v;

    if (at + (unsigned long)n > (unsigned long)o->size)
        die("damaged object file", o->name);
    v = 0;
    while (n-- > 0)
        v = v << 8 | o->data[at + (unsigned long)n];
    return v;
}

/* Append the names of the global symbols that o defines. */
static long index_object(const Object *o, Text *names)
{
    unsigned long sections, sec, syms, size, strings, s, at;
    int nsec, i;
    long count;
    const char *name;

    if (o->size < 64 || memcmp(o->data, "\177ELF\2\1", 6) != 0)
        die("not an ELF64 object file", o->name);
    sections = get(o, 40, 8);
    nsec = (int)get(o, 60, 2);
    count = 0;
    for (i = 0; i < nsec; i++) {
        sec = sections + (unsigned long)i * 64;
        if (get(o, sec + 4, 4) != 2)          /* SHT_SYMTAB */
            continue;
        syms = get(o, sec + 24, 8);
        size = get(o, sec + 32, 8);
        strings = get(o, sections + get(o, sec + 40, 4) * 64 + 24, 8);
        for (s = syms; s < syms + size; s += 24) {
            /* global or weak, and in some section */
            if (get(o, s + 4, 1) >> 4 == 0 || get(o, s + 6, 2) == 0)
                continue;
            at = strings + get(o, s, 4);
            get(o, at, 1);
            name = (const char *)o->data + at;
            add(names, name, (long)strlen(name) + 1);
            count++;
        }
    }
    return count;
}

static void header(FILE *f, const char *name, long size)
{
    fprintf(f, "%-16s%-12d%-6d%-6d%-8s%-10ld`\n", name, 0, 0, 0, "644",
            size);
}

static void big_endian(FILE *f, long v)
{
    putc((int)(v >> 24 & 255), f);
    putc((int)(v >> 16 & 255), f);
    putc((int)(v >> 8 & 255), f);
    putc((int)(v & 255), f);
}

int main(int argc, char **argv)
{
    Object *objs;
    Text symbols, long_names;
    long *counts, total, at, k;
    int n, i;
    const char *base;
    char name[32];
    FILE *f;

    if (argc < 3) {
        fprintf(stderr, "usage: c89-ar library.a object.o...\n");
        return EXIT_FAILURE;
    }
    n = argc - 2;
    objs = calloc((size_t)n, sizeof *objs);
    counts = calloc((size_t)n, sizeof *counts);
    if (!objs || !counts)
        die("out of memory", "c89-ar");
    memset(&symbols, 0, sizeof symbols);
    memset(&long_names, 0, sizeof long_names);
    total = 0;
    for (i = 0; i < n; i++) {
        objs[i].name = argv[i + 2];
        read_object(&objs[i]);
        counts[i] = index_object(&objs[i], &symbols);
        total += counts[i];
        base = strrchr(objs[i].name, '/');
        base = base ? base + 1 : objs[i].name;
        objs[i].long_name = -1;
        if (strlen(base) > 15) {
            objs[i].long_name = long_names.len;
            add(&long_names, base, (long)strlen(base));
            add(&long_names, "/\n", 2);
        }
    }
    if (symbols.len % 2)
        add(&symbols, "", 1);
    if (long_names.len % 2)
        add(&long_names, "\n", 1);
    at = 8 + 60 + 4 + 4 * total + symbols.len;
    if (long_names.len)
        at += 60 + long_names.len;
    for (i = 0; i < n; i++) {
        objs[i].offset = at;
        at += 60 + objs[i].size + objs[i].size % 2;
    }
    f = fopen(argv[1], "wb");
    if (!f)
        die("cannot write", argv[1]);
    fputs("!<arch>\n", f);
    header(f, "/", 4 + 4 * total + symbols.len);
    big_endian(f, total);
    for (i = 0; i < n; i++)
        for (k = 0; k < counts[i]; k++)
            big_endian(f, objs[i].offset);
    if (symbols.len)
        fwrite(symbols.p, 1, (size_t)symbols.len, f);
    if (long_names.len) {
        header(f, "//", long_names.len);
        fwrite(long_names.p, 1, (size_t)long_names.len, f);
    }
    for (i = 0; i < n; i++) {
        base = strrchr(objs[i].name, '/');
        base = base ? base + 1 : objs[i].name;
        if (objs[i].long_name >= 0) {
            sprintf(name, "/%ld", objs[i].long_name);
        } else {
            strcpy(name, base);
            strcat(name, "/");
        }
        header(f, name, objs[i].size);
        fwrite(objs[i].data, 1, (size_t)objs[i].size, f);
        if (objs[i].size % 2)
            putc('\n', f);
    }
    if (ferror(f) || fclose(f) != 0) {
        remove(argv[1]);
        die("write error", argv[1]);
    }
    return 0;
}
