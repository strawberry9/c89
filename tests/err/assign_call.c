/* 6.3.16 constraint: a function call is not an lvalue */
int g(void);
void f(void) { g() = 1; }
