/* 6.3.15 constraint: ?: with void and int */
void g(void);
void f(int a) { a ? g() : 1; }
