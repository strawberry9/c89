/* 6.5.7 constraint: an object of incomplete type cannot be initialized */
struct s;
struct s x = { 1 };
