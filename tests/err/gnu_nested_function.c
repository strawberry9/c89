/* 6.6.2 syntax: nested function definition */
int f(void) { int g(void) { return 1; } return g(); }
