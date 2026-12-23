/* 6.2.2.1/6.3.2.1: an array that is not an lvalue does not decay, so it cannot be subscripted */
struct s { int a[3]; };
struct s g(void);
int f(void) { return g().a[1]; }
