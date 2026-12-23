/* 6.3.3 syntax: address of label */
int f(void) { void *p = &&l; l: return p != 0; }
