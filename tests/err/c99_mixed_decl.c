/* 6.6.2 syntax: declarations must precede statements in a block */
int f(void) { int a; a = 1; int b; b = a; return b; }
