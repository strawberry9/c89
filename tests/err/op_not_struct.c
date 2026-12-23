/* 6.3.3.3 constraint: ! needs a scalar operand */
struct s { int a; };
int f(struct s x) { return !x; }
