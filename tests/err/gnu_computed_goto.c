/* 6.6.6.1 syntax: goto needs an identifier */
int f(void *p) { goto *p; l: return 0; }
