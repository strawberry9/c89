/* 6.3.16 constraint: a structure with a const member is not modifiable */
struct s { const int a; int b; };
void f(struct s *p, struct s *q) { *p = *q; }
