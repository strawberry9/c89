/* 6.6.4.2 constraint: controlling expression must be integral (pointer) */
int f(int *a) { switch (a) { case 0: return 1; } return 0; }
