/* 6.3.6 constraint: structure operand of + */
struct s { int a; };
int f(struct s x) { return x + 1; }
