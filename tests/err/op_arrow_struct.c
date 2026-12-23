/* 6.3.2.3 constraint: -> on a structure */
struct s { int a; };
int f(struct s x) { return x->a; }
