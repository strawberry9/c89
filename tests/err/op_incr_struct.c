/* 6.3.2.4 constraint: ++ needs a scalar */
struct s { int a; };
void f(struct s x) { x++; }
