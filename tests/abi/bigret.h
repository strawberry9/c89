#include <stdio.h>
#include <string.h>
#define CHECK(c) do { if (!(c)) { printf("line %d: %s\n", __LINE__, #c); failures++; } } while (0)
extern int failures; struct big { char name[40]; double v[4]; int n; }; struct small { short a, b; }; struct bf { unsigned a : 5; int b : 12; unsigned c : 30; }; struct bfd { unsigned a : 9; float f; double d; };
struct big make(int n, const char *s, double d); struct big chain(struct big b, int k, struct big *seen); struct small pair(short a, short b); double total(struct big a, int n, struct big b, struct small s, double d); struct bf bits(struct bf a, struct bfd b, struct bf *q); struct bfd bfd(struct bf a, int k);
typedef struct big (*maker)(int, const char *, double); struct big via(maker m, int n); typedef struct small (*smaker)(short, short); struct small svia(smaker const *t, int i); maker get_maker(void);
