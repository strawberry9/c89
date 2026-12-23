/* 6.6.4.2 constraint: case values equal after conversion to the promoted controlling type */
int f(unsigned a) { switch (a) { case -1: return 1; case 4294967295u: return 2; } return 0; }
