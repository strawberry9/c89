/* 6.3.2.3 constraint: -> on a pointer to an incomplete type */
struct s;
int f(struct s *p) { return p->a; }
