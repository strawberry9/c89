#include <stdio.h>
#include <stddef.h>
#define CHECK(c) do { if (!(c)) { printf("line %d: %s\n", __LINE__, #c); failures++; } } while (0)
extern int failures;
struct bits { unsigned a : 3; int b : 7; unsigned c : 22; int d : 5; int : 0; unsigned e : 1; int f : 31; char g; unsigned h : 9; short i; unsigned j : 17; };
struct pack { char a; short b; char c; int d; char e; long f; char g; double h; char i; long double j; char k; float l; char m[3]; void *n; };
union un { char c[7]; short s[3]; struct { int x; char y; } z; }; struct arr { union un u[2]; struct bits b[2]; char tail; };
enum e { E0, E1, E7 = 7 }; struct flags { enum e a, b; int (*fn)(int); const char *names[2]; };
extern char gc; extern short gs; extern int gi, common; extern long gl; extern float gf; extern double gd; extern long double gld; extern char gstr[]; extern const char *const gptr; extern int g2d[2][3]; extern int *gip; extern struct bits gb; extern struct pack gp; extern struct arr ga; extern struct flags gfl; extern int (*gfp)(int);
int check_b(void); size_t layout(int i); struct bits bits_id(struct bits b); void fill(struct bits *b, struct pack *p); int twice(int);
