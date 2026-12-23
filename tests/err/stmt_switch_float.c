/* 6.6.4.2 constraint: controlling expression must be integral */
int f(double a) { switch (a) { case 1: return 1; } return 0; }
