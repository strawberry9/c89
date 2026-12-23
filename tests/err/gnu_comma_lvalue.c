/* 6.3.16 constraint: a comma expression is not an lvalue */
void f(int a, int b) { (a, b) = 1; }
