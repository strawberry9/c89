/* 6.3.16.1 constraint: incompatible object pointers */
void f(int *p, long *q) { p = q; }
