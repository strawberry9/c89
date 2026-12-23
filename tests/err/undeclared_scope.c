/* 6.1.2.1: an identifier is not visible after its block ends */
int f(void) { { int a = 1; a++; } return a; }
