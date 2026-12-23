/* 6.5.2.1 constraint: bit-field width must be constant */
int n;
struct s { int a : n; };
