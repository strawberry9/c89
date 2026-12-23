/* 6.3.15 constraint: first operand of ?: must be scalar */
struct s { int a; };
int f(struct s x) { return x ? 1 : 2; }
