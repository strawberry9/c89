/* 6.3.16 constraint: a function is not an lvalue */
int g(void);
void f(void) { g = 0; }
