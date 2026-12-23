/* 6.6.4.2 constraint: duplicate case value */
int f(int a) { switch (a) { case 1: return 1; case 2 - 1: return 2; } return 0; }
