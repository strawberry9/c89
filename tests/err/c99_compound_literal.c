/* 6.3.4 syntax: compound literals */
struct s { int a; };
int g(struct s *);
int f(void) { return g(&(struct s){ 1 }); }
