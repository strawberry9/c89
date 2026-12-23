/* 6.3.16.1 constraint: char * and unsigned char * are incompatible */
void f(char *p, unsigned char *q) { p = q; }
