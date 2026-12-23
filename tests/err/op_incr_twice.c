/* 6.3.3.1 constraint: ++a is not an lvalue */
int f(int a) { return ++a++; }
