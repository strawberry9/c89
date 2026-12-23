/* 6.3.6 constraint: arithmetic on a pointer to void */
int f(void *p) { return p + 1 != 0; }
