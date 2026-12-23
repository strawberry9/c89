/* 6.7 constraint: internal-linkage function used but never defined */
static int f(void);
int g(void) { return f(); }
