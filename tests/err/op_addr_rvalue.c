/* 6.3.3.2 constraint: & needs an lvalue */
int f(int a) { return &(a + 1) != 0; }
