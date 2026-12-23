/* 6.3.2.2 constraint: structure passed for int */
struct s { int a; };
int g(int);
int f(struct s x) { return g(x); }
