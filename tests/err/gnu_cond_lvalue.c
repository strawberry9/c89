/* 6.3.16 constraint: a conditional expression is not an lvalue */
void f(int a, int b) { (a ? a : b) = 1; }
