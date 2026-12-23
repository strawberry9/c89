/* 6.6.5 constraint: controlling expression must be scalar */
struct s { int a; };
void f(struct s x) { for (; x; ) ; }
