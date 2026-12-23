/* 6.3.16 constraint: a cast is not an lvalue */
void f(int a) { (char)a = 1; }
