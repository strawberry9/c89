/* 6.3.16.1 constraint: different structure types */
struct a { int x; } a;
struct b { int x; } b;
void f(void) { a = b; }
