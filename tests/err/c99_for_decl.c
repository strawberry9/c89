/* 6.6.5 syntax: no declaration in for */
int f(void) { int s = 0; for (int i = 0; i < 3; i++) s += i; return s; }
