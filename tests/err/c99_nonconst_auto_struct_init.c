/* 6.5.7 constraint: brace-enclosed initializers must be constant even for automatic structures */
struct s { int a, b; };
int g(void);
int f(void) { struct s x = { 1, g() }; return x.a; }
