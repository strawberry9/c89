/* 6.3.16 constraint: a member of a const structure is const */
struct s { int a; };
void f(const struct s *p) { p->a = 1; }
