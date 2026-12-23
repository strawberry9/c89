/* 6.5.7 constraint: static initializer cannot call a function */
int g(void);
int x = g();
