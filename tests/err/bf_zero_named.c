/* 6.5.2.1 constraint: a zero-width bit-field must be unnamed */
struct s { int a : 0; };
