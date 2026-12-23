/* 6.5.2.1 constraint: a structure cannot contain itself */
struct s { int a; struct s b; };
