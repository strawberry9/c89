/* 6.3.2.3 constraint: . on a pointer */
struct s { int a; };
int f(struct s *p) { return p.a; }
