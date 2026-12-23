/* 6.3.16.1 constraint: function pointer to void * */
int g(void);
void f(void *p) { p = g; }
