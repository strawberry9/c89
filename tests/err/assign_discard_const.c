/* 6.3.16.1 constraint: assignment discards const */
void f(char *p, const char *q) { p = q; }
