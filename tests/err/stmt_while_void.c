/* 6.6.5 constraint: controlling expression must be scalar (void) */
void g(void);
void f(void) { while (g()) ; }
