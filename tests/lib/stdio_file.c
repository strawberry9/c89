/* Files: every mode, positioning, ungetc, end-of-file and error indicators, buffering, update streams. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define F1 "file1.tmp"
#define F2 "file2.tmp"
#define CHECK(c) do { if (!(c)) printf("line %d: %s\n", __LINE__, #c); } while (0)
static void put(const char *name, const char *text) { FILE *f = fopen(name, "wb"); fwrite(text, 1, strlen(text), f); CHECK(fclose(f) == 0); }
static void show(const char *name) { FILE *f = fopen(name, "rb"); int c; if (!f) { printf("%s: absent\n", name); return; } printf("{"); while ((c = getc(f)) != EOF) if (c == '\n') printf("\\n"); else if (c < 32) printf("\\%o", c); else putchar(c); printf("}\n"); CHECK(feof(f) && !ferror(f)); fclose(f); }
static void modes(void)
{
    static const char *const m[] = { "r", "w", "a", "r+", "w+", "a+", "rb", "wb", "ab", "r+b", "rb+", "w+b", "wb+", "a+b", "ab+" }; int i, k, c; FILE *f; char buf[20];
    for (i = 0; i < 15; i++) for (k = 0; k < 2; k++) {
        if (k) put(F1, "12345"); else remove(F1); printf("%s %s: ", m[i], k ? "existing" : "new"); f = fopen(F1, m[i]); if (!f) { puts("cannot open"); continue; }
        if (m[i][0] == 'r' || strchr(m[i], '+')) { if (m[i][0] == 'a') rewind(f); c = getc(f); printf("read %d, ", c); rewind(f); } else { c = getc(f); printf("read %d error %d, ", c, ferror(f) != 0); clearerr(f); }
        if (m[i][0] != 'r' || strchr(m[i], '+')) { fseek(f, 0L, SEEK_SET); c = fputs("AB", f); printf("write %d, ", c >= 0); } else { c = putc('x', f); printf("write %d error %d, ", c, ferror(f) != 0); clearerr(f); }
        if (strchr(m[i], '+')) { fseek(f, 1L, SEEK_SET); buf[0] = 0; CHECK(fgets(buf, 20, f) != NULL || i); printf("then \"%s\" ", buf); } CHECK(fclose(f) == 0); show(F1);
    }
    remove(F1);
}
static void reading(void)
{
    FILE *f; char b[50]; int c; size_t n; fpos_t pos; long t; put(F1, "line 1\nline two\n\nno newline at end"); f = fopen(F1, "r");
    printf("[%s]", fgets(b, 50, f)); printf("[%s]", fgets(b, 6, f)); printf("[%s]", fgets(b, 2, f)); CHECK(fgetpos(f, &pos) == 0); t = ftell(f); printf("[%s]", fgets(b, 50, f)); printf("[%s]", fgets(b, 50, f)); printf("[%s]", fgets(b, 50, f)); CHECK(feof(f)); strcpy(b, "same"); CHECK(fgets(b, 50, f) == NULL && !strcmp(b, "same")); printf("%ld\n", t);
    CHECK(fsetpos(f, &pos) == 0 && !feof(f)); CHECK(ftell(f) == t); c = getc(f); printf("%c", c); CHECK(ungetc('U', f) == 'U'); printf("%c", getc(f)); ungetc(c, f); printf("%s", fgets(b, 50, f)); CHECK(fseek(f, -3L, SEEK_END) == 0); n = fread(b, 1, 10, f); printf("%d %.3s %d\n", (int)n, b, feof(f) != 0); CHECK(ungetc('Q', f) == 'Q' && !feof(f)); CHECK(getc(f) == 'Q'); CHECK(getc(f) == EOF && feof(f)); CHECK(ungetc(EOF, f) == EOF); clearerr(f); CHECK(!feof(f));
    CHECK(fseek(f, 5L, SEEK_SET) == 0); CHECK(fseek(f, 2L, SEEK_CUR) == 0); CHECK(ftell(f) == 7); c = getc(f); ungetc('#', f); CHECK(ftell(f) == 7); CHECK(fseek(f, 0L, SEEK_CUR) == 0); printf("%c%c ", c, getc(f)); getc(f); ungetc('#', f); CHECK(fseek(f, 1L, SEEK_CUR) == 0); printf("%c\n", getc(f)); rewind(f); n = fread(b, 4, 3, f); printf("%d %ld ", (int)n, ftell(f)); CHECK(fseek(f, -6L, SEEK_END) == 0); n = fread(b, 4, 3, f); printf("%d %d\n", (int)n, feof(f) != 0); CHECK(fread(b, 0, 5, f) == 0 && fread(b, 5, 0, f) == 0); CHECK(fseek(f, 10000L, SEEK_SET) == 0 && getc(f) == EOF); CHECK(fseek(f, -1L, SEEK_SET) != 0); fclose(f);
    put(F1, ""); f = fopen(F1, "r"); CHECK(!feof(f)); CHECK(getc(f) == EOF && feof(f)); CHECK(fgets(b, 50, f) == NULL); ungetc('z', f); CHECK(!feof(f)); CHECK(fgets(b, 50, f) != NULL && !strcmp(b, "z")); fclose(f);
}
static void update(void)
{
    FILE *f = fopen(F1, "w+"); int i, c; char b[50]; for (i = 0; i < 10; i++) fprintf(f, "rec%d ", i); fseek(f, 10L, SEEK_SET); CHECK(fscanf(f, "%s", b) == 1); printf("%s ", b); fseek(f, 0L, SEEK_CUR); fputs("+++++", f); fflush(f); c = getc(f); printf("%c ", c); fseek(f, 0L, SEEK_END); fputs("end", f); rewind(f); fputs("R", f); fseek(f, 0L, SEEK_CUR); printf("%c ", getc(f)); fseek(f, -1L, SEEK_END); printf("%c\n", getc(f)); CHECK(getc(f) == EOF); fseek(f, 0L, SEEK_END); putc('!', f); fclose(f); show(F1);
    f = fopen(F1, "a+"); fputs("(1)", f); rewind(f); CHECK(getc(f) == 'R'); fseek(f, 2L, SEEK_SET); fputs("(2)", f); printf("%ld\n", ftell(f)); fclose(f); show(F1); { FILE *a = fopen(F2, "a"), *b2 = fopen(F2, "a"); fputs("one", a); fflush(a); fputs("two", b2); fflush(b2); fputs("three", a); fclose(b2); fclose(a); show(F2); }
    f = fopen(F1, "w+"); fputs("abc", f); fseek(f, 6L, SEEK_SET); fputs("x", f); fclose(f); show(F1);
}
static void buffers(void)
{
    static char big[9000]; int m, s, i, bad = 0; static const int modes_[] = { _IOFBF, _IOLBF, _IONBF }; static const size_t sz[] = { 1, 2, 7, 512, 8192 }; static char data[20000], back[20001];
    for (i = 0; i < 20000; i++) data[i] = (char)(i * 31 % 251 == 10 ? 11 : i * 31 % 251); 
    for (m = 0; m < 3; m++) for (s = 0; s < 5; s++) { FILE *f = fopen(F1, "wb"); size_t n = 0, k; CHECK(setvbuf(f, big, modes_[m], sz[s]) == 0); for (i = 1; n < 20000; i = i * 3 % 1009 + 1) { k = i > (int)(20000 - n) ? 20000 - n : (size_t)i; if (i % 4 == 0) { putc(data[n], f); k = 1; } else CHECK(fwrite(data + n, 1, k, f) == k); n += k; } CHECK(ftell(f) == 20000); CHECK(fclose(f) == 0); f = fopen(F1, "rb"); setvbuf(f, m == 1 ? NULL : big, modes_[m], sz[s]); for (n = 0; (k = fread(back + n, 1, 1 + n % 700 < sizeof back - n ? 1 + n % 700 : sizeof back - n, f)) > 0; ) { int c; n += k; if (n % 3 == 0 && (c = getc(f)) != EOF) back[n++] = (char)c; } if (n != 20000 || memcmp(data, back, n)) bad++; fseek(f, 12345L, SEEK_SET); if ((char)getc(f) != data[12345]) bad++; fseek(f, -5000L, SEEK_CUR); if ((char)getc(f) != data[7346]) bad++; fclose(f); }
    printf("buffers: %d bad\n", bad); { FILE *f = fopen(F1, "w"), *g; setbuf(f, NULL); fputs("unbuffered", f); g = fopen(F1, "r"); printf("%s\n", fgets(back, 100, g)); fclose(g); fclose(f); f = fopen(F1, "w"); setbuf(f, malloc(BUFSIZ)); fputs("in the buffer", f); fflush(f); g = fopen(F1, "r"); printf("%s\n", fgets(back, 100, g)); fclose(g); fputs("...", f); fflush(NULL); show(F1); fclose(f); }
}
static void names(void)
{
    char t1[L_tmpnam], *t2; FILE *f, *many[8]; int i; put(F1, "renamed"); CHECK(rename(F1, F2) == 0); show(F1); show(F2); CHECK(remove(F2) == 0); CHECK(remove(F2) != 0); CHECK(rename("no-such-file", F1) != 0); CHECK(fopen("no-such-dir/x", "w") == NULL); CHECK(tmpnam(t1) == t1); t2 = tmpnam(NULL); CHECK(t2 && strcmp(t1, t2)); f = fopen(t1, "r"); CHECK(f == NULL);
    for (i = 0; i < 8 - 3; i++) { CHECK((many[i] = tmpfile()) != NULL); fprintf(many[i], "tmp %d", i); } for (i = 0; i < 8 - 3; i++) { int v = -1; rewind(many[i]); fscanf(many[i], "tmp %d", &v); CHECK(v == i); fclose(many[i]); }
    f = fopen(F1, "w"); fputs("first", f); f = freopen(F2, "w", f); CHECK(f != NULL); fputs("second", f); fclose(f); show(F1); show(F2); remove(F1); remove(F2);
    CHECK(freopen(F1, "w", stderr) == stderr); fprintf(stderr, "to stderr %d;", 1); perror("prefix"); fclose(stderr); f = fopen(F1, "r"); { char b[100]; b[0] = 0; fgets(b, 100, f); CHECK(!strncmp(b, "to stderr 1;prefix: ", 20) && strlen(b) > 21); } fclose(f);
}
static void standard_input(void)
{
    char b[100]; int c, n; put(F1, "from gets\n42 words here\nlast\n\nx"); CHECK(freopen(F1, "r", stdin) == stdin); printf("[%s]", fgets(b, 100, stdin)); c = getchar(); ungetc(c, stdin); CHECK(scanf("%d%s", &n, b) == 2); printf("%d %s ", n, b); scanf("%*[^\n]"); printf("%d ", getchar()); while ((c = getchar()) != EOF) putchar(c == '\n' ? '/' : c); printf(" %d\n", feof(stdin) != 0); remove(F1);
    CHECK(freopen(F1, "w", stdout) != NULL); printf("captured\n"); puts("output"); fclose(stdout);
}
int main(void)
{
    remove(F1); remove(F2); modes(); reading(); update(); buffers(); names(); { FILE *keep = NULL; (void)keep; standard_input(); }
    { FILE *f = fopen(F1, "r"); char b[50]; int ok = f && fgets(b, 50, f) && !strcmp(b, "captured\n") && fgets(b, 50, f) && !strcmp(b, "output\n"); if (f) fclose(f); remove(F1); return ok ? 0 : 3; }
}
