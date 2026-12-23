/* 6.6.4 syntax: a declaration is not a statement */
int f(int a) { if (a) int b = 1; return a; }
