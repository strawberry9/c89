/* 6.6.4.1 constraint: controlling expression must be scalar */
struct s { int a; };
int f(struct s x) { if (x) return 1; return 0; }
