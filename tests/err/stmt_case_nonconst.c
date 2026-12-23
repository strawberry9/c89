/* 6.6.4.2 constraint: case label must be constant */
int f(int a, int b) { switch (a) { case b: return 1; } return 0; }
