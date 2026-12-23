/* 6.6.6.1 constraint: labels have function scope */
int f(void) { l: return 0; }
void g(void) { goto l; }
