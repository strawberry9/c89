/* 6.3.3.4 constraint: sizeof a bit-field */
struct s { int a : 3; } x;
unsigned long n = sizeof x.a;
