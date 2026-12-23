/* 6.3.16.1 constraint: char ** to const char ** */
void f(const char **p, char **q) { p = q; }
