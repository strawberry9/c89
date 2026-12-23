#include <stdio.h>
extern int shared, tab[]; int common1; extern double big[1000]; extern int maybe(void) __attribute__((weak));
int weakfn(void) __attribute__((weak)); int weakfn(void) { return 1; }
int over(void) __attribute__((weak)); int over(void) { return 1; }
extern const char *const names[]; int twice(int); extern int (*fp)(int); extern char _end[], _edata[], _etext[], __bss_start[];
static int local[300]; 
int main(void) { int i, s = 0; for (i = 0; i < 300; i++) s += local[i]; common1 += 5; big[999] = 2.5;
 printf("%d %d %d %d %d\n", shared, tab[2], common1, s, maybe ? maybe() : -1);
 printf("%d %d %s %d %d %g\n", weakfn(), over(), names[1], twice(21), fp(4), big[999]);
 printf("%d %d %d\n", _etext < _edata, _edata <= __bss_start, __bss_start < _end);
 switch (s + shared) { case 1: puts("1"); break; case 2: puts("2"); break; case 3: puts("3"); break; case 7: puts("seven"); break; case 5: puts("5"); break; case 6: puts("6"); }
 return 0; }
