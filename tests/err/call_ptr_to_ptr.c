/* 6.3.2.2 constraint: a pointer to a function pointer is not callable */
int f(int (**p)(void)) { return p(); }
