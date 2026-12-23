/* syntax: a typedef name is not an expression */
typedef int T;
int f(void) { return T + 1; }
