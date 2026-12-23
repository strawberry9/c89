/* 6.3.3.2 constraint: & on part of a register object */
struct s { int a; };
int f(void) { register struct s x; return &x.a != 0; }
