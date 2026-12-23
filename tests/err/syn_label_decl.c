/* 6.6.1 syntax: a label cannot precede a declaration */
int f(void) { l: int a = 0; return a; }
