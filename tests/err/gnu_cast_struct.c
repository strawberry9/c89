/* 6.3.4 constraint: cast to a structure type, even its own */
struct s { int i; };
struct s f(struct s a) { return (struct s)a; }
