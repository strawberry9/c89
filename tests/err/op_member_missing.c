/* 6.3.2.3 constraint: no such member */
struct s { int a; };
int f(struct s x) { return x.b; }
