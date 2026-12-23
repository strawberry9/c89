/* 6.3.9 constraint: void * == pointer to function */
int f(void *p, int (*q)(void)) { return p == q; }
