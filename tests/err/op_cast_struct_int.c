/* 6.3.4 constraint: cast of a structure to int */
struct s { int a; };
int f(struct s x) { return (int)x; }
