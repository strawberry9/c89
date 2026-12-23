/* 6.3.3.2 constraint: & on a register object */
int f(void) { register int a = 1; return &a != 0; }
