/* syntax: generic selection */
int f(void) { int x = 0; return _Generic(x, int: 1, default: 2); }
