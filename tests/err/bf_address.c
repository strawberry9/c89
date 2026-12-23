/* 6.3.3.2 constraint: address of a bit-field */
struct s { int a : 3; } x;
int f(void) { return &x.a != 0; }
