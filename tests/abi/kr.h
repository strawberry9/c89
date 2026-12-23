#include <stdio.h>
#define CHECK(c) do { if (!(c)) { printf("line %d: %s\n", __LINE__, #c); failures++; } } while (0)
extern int failures; struct s { char a; float b; }; struct b { int v[9]; };
/* no prototypes on purpose */
int narrow(); float flt(); double sum(); struct s swap(); struct b bigs(); char *pick(); long double ld(); int callback(); void nothing(); int with_proto(int, double, char *);
