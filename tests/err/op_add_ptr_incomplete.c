/* 6.3.6 constraint: arithmetic on a pointer to an incomplete type */
struct s;
struct s *f(struct s *p) { return p + 1; }
