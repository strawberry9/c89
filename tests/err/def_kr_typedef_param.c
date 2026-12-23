/* 6.7.1 constraint: a typedef name cannot be redeclared as a parameter */
typedef int T;
int f(T) int T; { return 0; }
