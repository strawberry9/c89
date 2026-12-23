/* 6.7.1 constraint: a function definition cannot return an incomplete type */
struct s;
struct s *p;
struct s f(void) { return *p; }
