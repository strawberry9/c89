/* syntax: typeof is an ordinary identifier */
int f(void) { int a = 1; typeof(a) b = a; return b; }
