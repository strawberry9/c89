/* 6.8.1 constraint: no assignment in #if */
#define A 1
#if A = 1
#endif
int x;
