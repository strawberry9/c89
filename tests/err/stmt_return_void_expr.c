/* 6.6.6.4 constraint: return with a void expression in a void function */
void g(void);
void f(void) { return g(); }
