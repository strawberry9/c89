/* 6.3.16.1 constraint: void value assigned */
void g(void);
void f(int a) { a = g(); }
