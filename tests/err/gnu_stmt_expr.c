/* 6.3.1 syntax: statement expression */
int f(void) { return ({ int a = 1; a; }); }
