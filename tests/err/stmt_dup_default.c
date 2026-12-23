/* 6.6.4.2 constraint: two default labels */
int f(int a) { switch (a) { default: return 1; case 1: return 3; default: return 2; } }
