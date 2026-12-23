/* 6.3.16 constraint: an enumeration constant is not an lvalue */
enum { A };
void f(void) { A = 1; }
