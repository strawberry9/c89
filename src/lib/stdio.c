/* stdio.c - streams */
#include <stdlib.h>
#include <string.h>
#include "internal.h"

static Uchar in_buf[BUFSIZ], out_buf[BUFSIZ];

File __stdio_files[3] = {
    {0, F_READ | F_STATIC, -1, 0, in_buf, BUFSIZ},
    {1, F_WRITE | F_STATIC, -1, 0, out_buf, BUFSIZ},
    {2, F_WRITE | F_STATIC, _IONBF}
};
FILE *stdin = (FILE *)&__stdio_files[0];
FILE *stdout = (FILE *)&__stdio_files[1];
FILE *stderr = (FILE *)&__stdio_files[2];
File *__open_files;

/* ---- buffers ---- */

static void flush_all(void)
{
    File *f;

    __flush(&__stdio_files[1]);
    for (f = __open_files; f; f = f->next)
        if (f->flags & F_WR)
            __flush(f);
}

/* Settle buffering on first use. */
static void prepare(File *f)
{
    char termios[64];

    __exit_streams = flush_all;
    if (f->mode < 0)
        f->mode = f != &__stdio_files[0]
            && SYS3(SYS_IOCTL, f->fd, 0x5401, termios) == 0    /* a tty? */
            ? _IOLBF : _IOFBF;
    if (f->mode != _IONBF && !f->buf) {
        f->buf = malloc(BUFSIZ);
        f->size = BUFSIZ;
        if (f->buf)
            f->flags |= F_OWNBUF;
        else
            f->mode = _IONBF;
    }
    if (f->mode == _IONBF && !f->buf) {
        f->buf = f->tiny;
        f->size = 1;
    }
}

static int write_out(File *f, const Uchar *p, size_t n)
{
    long r;

    while (n > 0) {
        r = SYS3(SYS_WRITE, f->fd, p, n);
        if (r == -E_INTR)
            continue;
        if (__sysret(r) < 0) {
            f->flags |= F_ERR;
            return EOF;
        }
        p += r;
        n -= (size_t)r;
    }
    return 0;
}

/* Write out pending output, or forget buffered input. */
int __flush(File *f)
{
    int r;
    long back;

    r = 0;
    if (f->flags & F_WR) {
        r = write_out(f, f->buf, (size_t)(f->pos - f->buf));
        f->pos = f->buf;
        f->end = f->buf + f->size;
    } else if (f->flags & F_RD) {
        back = f->end - f->pos + f->nunget;
        if (back)
            SYS3(SYS_LSEEK, f->fd, -back, SEEK_CUR);
        f->nunget = 0;
        f->pos = f->end = f->buf;
        f->flags &= ~F_RD;
    }
    return r;
}

static int begin_write(File *f)
{
    if (!(f->flags & F_WRITE)) {
        errno = E_BADF;
        f->flags |= F_ERR;
        return EOF;
    }
    if (f->flags & F_RD)
        __flush(f);
    prepare(f);
    f->flags = (f->flags & ~F_EOF) | F_WR;
    f->pos = f->buf;
    f->end = f->buf + f->size;
    return 0;
}

int __refill(File *f)
{
    long r;
    File *out;

    if (f->flags & F_STR) {
        f->flags |= F_EOF;
        return EOF;
    }
    if (!(f->flags & F_READ)) {
        errno = E_BADF;
        f->flags |= F_ERR;
        return EOF;
    }
    if (f->flags & F_WR) {
        __flush(f);
        f->flags &= ~F_WR;
    }
    prepare(f);
    f->flags |= F_RD;
    f->pos = f->end = f->buf;
    if (f->flags & F_EOF)
        return EOF;
    out = &__stdio_files[1];          /* show prompts before waiting */
    if (f->mode != _IOFBF || f == &__stdio_files[0])
        if ((out->flags & F_WR) && out->mode == _IOLBF)
            __flush(out);
    do
        r = SYS3(SYS_READ, f->fd, f->buf, f->size);
    while (r == -E_INTR);
    if (r <= 0) {
        f->flags |= r < 0 ? F_ERR : F_EOF;
        __sysret(r);
        return EOF;
    }
    f->end = f->buf + r;
    return *f->pos++;
}

int __getc(File *f)
{
    if (f->nunget)
        return f->unget[--f->nunget];
    if (f->pos < f->end && !(f->flags & F_WR))
        return *f->pos++;
    return __refill(f);
}

void __ungetc(int c, File *f)
{
    if (c != EOF && f->nunget < (int)sizeof f->unget) {
        f->unget[f->nunget++] = (Uchar)c;
        f->flags &= ~F_EOF;
    }
}

/* ---- opening and closing ---- */

static int parse_mode(const char *mode, int *flags)
{
    int plus;
    const char *p;

    plus = 0;
    for (p = mode; *p; p++)
        if (*p == '+')
            plus = 1;
    switch (mode[0]) {
    case 'r':
        *flags = plus ? F_READ | F_WRITE : F_READ;
        return plus ? O_RDWR : O_RDONLY;
    case 'w':
        *flags = plus ? F_READ | F_WRITE : F_WRITE;
        return (plus ? O_RDWR : O_WRONLY) | O_CREAT | O_TRUNC;
    case 'a':
        *flags = (plus ? F_READ | F_WRITE : F_WRITE) | F_APPEND;
        return (plus ? O_RDWR : O_WRONLY) | O_CREAT | O_APPEND;
    }
    errno = E_INVAL;
    return -1;
}

/* Attach an open descriptor to the unused stream f, or to a new one. */
File *__new_stream(int fd, int flags, File *f)
{
    if (!f) {
        f = malloc(sizeof *f);
        if (!f)
            return NULL;
        memset(f, 0, sizeof *f);
        f->mode = -1;
        f->next = __open_files;
        __open_files = f;
    }
    f->fd = fd;
    f->flags = flags | (f->flags & (F_OWNBUF | F_STATIC));
    f->pos = f->end = f->buf;
    f->nunget = 0;
    return f;
}

static File *open_stream(const char *path, const char *mode, File *f)
{
    int how, flags;
    long fd;

    how = parse_mode(mode, &flags);
    if (how < 0)
        return NULL;
    fd = __sysret(SYS3(SYS_OPEN, path, how, 0666));
    if (fd < 0)
        return NULL;
    f = __new_stream((int)fd, flags, f);
    if (!f)
        SYS1(SYS_CLOSE, fd);
    return f;
}

FILE *fopen(const char *path, const char *mode)
{
    return (FILE *)open_stream(path, mode, NULL);
}

static int close_fd(File *f)
{
    int r;

    r = __flush(f);
    if (__sysret(SYS1(SYS_CLOSE, f->fd)) < 0)
        r = EOF;
    f->flags &= F_OWNBUF | F_STATIC;
    f->pos = f->end = f->buf;
    f->nunget = 0;
    f->fd = -1;
    return r;
}

static void destroy(File *f)
{
    File **p;

    if (f->flags & F_OWNBUF)
        free(f->buf);
    if (f->flags & F_STATIC) {
        f->flags = F_STATIC;
        f->buf = NULL;
        f->size = 0;
        f->mode = -1;
        return;
    }
    for (p = &__open_files; *p; p = &(*p)->next)
        if (*p == f) {
            *p = f->next;
            break;
        }
    free(f);
}

int fclose(FILE *fp)
{
    int r;

    r = close_fd((File *)fp);
    destroy((File *)fp);
    return r;
}

FILE *freopen(const char *path, const char *mode, FILE *fp)
{
    File *f;

    f = (File *)fp;
    if (f->fd >= 0)
        close_fd(f);
    if (!open_stream(path, mode, f)) {
        destroy(f);
        return NULL;
    }
    return fp;
}

int fflush(FILE *fp)
{
    File *f;
    int r;

    if (fp) {
        f = (File *)fp;
        return f->flags & F_WR ? __flush(f) : 0;
    }
    r = 0;
    if (__stdio_files[1].flags & F_WR)
        r = __flush(&__stdio_files[1]);
    for (f = __open_files; f; f = f->next)
        if ((f->flags & F_WR) && __flush(f) != 0)
            r = EOF;
    return r;
}

int setvbuf(FILE *fp, char *buf, int mode, size_t size)
{
    File *f;

    f = (File *)fp;
    if (mode < _IOFBF || mode > _IONBF)
        return -1;
    if (f->flags & (F_RD | F_WR)) {   /* too late; allowed to fail */
        if (__flush(f) != 0)
            return -1;
        f->flags &= ~(F_RD | F_WR);
    }
    if (f->flags & F_OWNBUF)
        free(f->buf);
    f->flags &= ~F_OWNBUF;
    f->mode = mode;
    f->buf = NULL;
    f->size = 0;
    if (mode != _IONBF && buf && size > 0) {
        f->buf = (Uchar *)buf;
        f->size = size;
    }
    f->pos = f->end = f->buf;
    return 0;
}

void setbuf(FILE *fp, char *buf)
{
    setvbuf(fp, buf, buf ? _IOFBF : _IONBF, BUFSIZ);
}

/* ---- output ---- */

int fputc(int c, FILE *fp)
{
    File *f;

    f = (File *)fp;
    if (!(f->flags & F_WR) && begin_write(f) != 0)
        return EOF;
    if (f->pos == f->end && __flush(f) != 0)
        return EOF;
    *f->pos++ = (Uchar)c;
    if (f->mode != _IOFBF && (f->mode == _IONBF || (Uchar)c == '\n')
        && __flush(f) != 0)
        return EOF;
    return (Uchar)c;
}

size_t __write_bytes(File *f, const char *s, size_t n)
{
    size_t i;

    if (f->flags & F_STR) {
        memcpy(f->pos, s, n);
        f->pos += n;
        return n;
    }
    if (n == 0)
        return 0;
    if (!(f->flags & F_WR) && begin_write(f) != 0)
        return 0;
    if (n > (size_t)(f->end - f->pos) || f->mode == _IONBF) {
        if (__flush(f) != 0)
            return 0;
        if (n >= f->size)
            return write_out(f, (const Uchar *)s, n) == 0 ? n : 0;
    }
    memcpy(f->pos, s, n);
    f->pos += n;
    if (f->mode == _IOLBF)
        for (i = n; i > 0; i--)
            if (s[i - 1] == '\n')
                return __flush(f) == 0 ? n : 0;
    return n;
}

size_t fwrite(const void *p, size_t size, size_t n, FILE *fp)
{
    size_t total;

    total = size * n;
    if (total == 0)
        return 0;
    return __write_bytes((File *)fp, p, total) == total ? n : 0;
}

int fputs(const char *s, FILE *fp)
{
    size_t n;

    n = strlen(s);
    return __write_bytes((File *)fp, s, n) == n ? 0 : EOF;
}

int puts(const char *s)
{
    return fputs(s, stdout) == EOF || fputc('\n', stdout) == EOF ? EOF : 0;
}

int putc(int c, FILE *fp) { return fputc(c, fp); }
int putchar(int c) { return fputc(c, stdout); }

/* ---- input ---- */

int fgetc(FILE *fp) { return __getc((File *)fp); }
int getc(FILE *fp) { return __getc((File *)fp); }
int getchar(void) { return __getc(&__stdio_files[0]); }

int ungetc(int c, FILE *fp)
{
    File *f;

    f = (File *)fp;
    if (c == EOF || f->nunget == (int)sizeof f->unget)
        return EOF;
    if (f->flags & F_WR) {
        __flush(f);
        f->flags &= ~F_WR;
        f->pos = f->end = f->buf;
    }
    f->flags |= F_RD;
    __ungetc(c, f);
    return (Uchar)c;
}

char *fgets(char *s, int n, FILE *fp)
{
    char *p;
    int c;

    if (n < 1)
        return NULL;
    p = s;
    c = 0;
    while (--n > 0 && (c = __getc((File *)fp)) != EOF)
        if ((*p++ = (char)c) == '\n')
            break;
    if (c == EOF && (p == s || (((File *)fp)->flags & F_ERR)))
        return NULL;                  /* the array must stay unchanged */
    *p = 0;
    return s;
}

char *gets(char *s)
{
    char *p;
    int c;

    for (p = s; (c = getchar()) != EOF && c != '\n';)
        *p++ = (char)c;
    if (c == EOF && (p == s || (((File *)stdin)->flags & F_ERR)))
        return NULL;
    *p = 0;
    return s;
}

size_t fread(void *to, size_t size, size_t n, FILE *fp)
{
    File *f;
    char *p;
    size_t left, k;
    int c;

    f = (File *)fp;
    p = to;
    left = size * n;
    if (left == 0)
        return 0;
    while (left > 0) {
        if (f->nunget == 0 && !(f->flags & F_WR) && f->pos < f->end) {
            k = (size_t)(f->end - f->pos);
            if (k > left)
                k = left;
            memcpy(p, f->pos, k);
            f->pos += k;
            p += k;
            left -= k;
            continue;
        }
        c = __getc(f);
        if (c == EOF)
            break;
        *p++ = (char)c;
        left--;
    }
    return (size * n - left) / size;
}

/* ---- positioning ---- */

int fseek(FILE *fp, long off, int whence)
{
    File *f;

    f = (File *)fp;
    /* leaving read mode moves the file offset back to the logical one, so
     * that SEEK_CUR works */
    if ((f->flags & (F_RD | F_WR)) && __flush(f) != 0)
        return -1;
    if (__sysret(SYS3(SYS_LSEEK, f->fd, off, whence)) < 0)
        return -1;
    f->nunget = 0;
    f->flags &= ~(F_RD | F_WR | F_EOF);
    f->pos = f->end = f->buf;
    return 0;
}

long ftell(FILE *fp)
{
    File *f;
    long r;

    f = (File *)fp;
    if ((f->flags & F_WR) && __flush(f) != 0)
        return -1;
    r = __sysret(SYS3(SYS_LSEEK, f->fd, 0, SEEK_CUR));
    if (r >= 0 && (f->flags & F_RD))
        r -= f->end - f->pos + f->nunget;
    return r;
}

void rewind(FILE *fp)
{
    fseek(fp, 0, SEEK_SET);
    ((File *)fp)->flags &= ~F_ERR;
}

int fgetpos(FILE *fp, fpos_t *pos)
{
    long r;

    r = ftell(fp);
    if (r < 0)
        return -1;
    memset(pos, 0, sizeof *pos);
    pos->__pos = r;
    return 0;
}

int fsetpos(FILE *fp, const fpos_t *pos)
{
    return fseek(fp, pos->__pos, SEEK_SET);
}

void clearerr(FILE *fp) { ((File *)fp)->flags &= ~(F_EOF | F_ERR); }
int feof(FILE *fp) { return (((File *)fp)->flags & F_EOF) != 0; }
int ferror(FILE *fp) { return (((File *)fp)->flags & F_ERR) != 0; }
