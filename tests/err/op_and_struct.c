/* 6.3.13 constraint: && needs scalar operands */
struct s { int a; };
int f(struct s x) { return x && 1; }
