/* atexit: 40 handlers in reverse order; exit flushes and closes. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int calls; static char last = 'z';
#define H(n) static void h##n(void) { calls++; printf("%d ", n); }
#define TEN(X, t) X(t##0) X(t##1) X(t##2) X(t##3) X(t##4) X(t##5) X(t##6) X(t##7) X(t##8) X(t##9)
TEN(H, 1) TEN(H, 2) TEN(H, 3) TEN(H, 4)
static void end(void) { printf("\n%d calls, last %c", calls, last); /* no newline: exit must flush */ }
static void twice(void) { last++; printf("twice "); }
#define REG(n) if (atexit(h##n)) printf("failed %d\n", n);
int main(int argc, char **argv)
{
    char cmd[600], buf[100]; FILE *f;
    if (argc > 1) { f = fopen("atexit.tmp", "w"); fputs("written without fclose", f); if (argv[1][0] == 'e') exit(0); return 0; }
    atexit(end); TEN(REG, 1) TEN(REG, 2) TEN(REG, 3) TEN(REG, 4) atexit(twice); atexit(twice);
    sprintf(cmd, "'%s' e", argv[0]); system(cmd); f = fopen("atexit.tmp", "r"); puts(fgets(buf, 100, f)); fclose(f); remove("atexit.tmp"); sprintf(cmd, "'%s' r", argv[0]); system(cmd); f = fopen("atexit.tmp", "r"); puts(fgets(buf, 100, f)); fclose(f); remove("atexit.tmp");
    last = 'a'; return 0;
}
