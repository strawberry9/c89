/* 6.7 constraint: two function definitions with internal linkage */
static int f(void) { return 1; }
static int f(void) { return 2; }
int g(void) { return f(); }
