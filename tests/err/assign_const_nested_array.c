/* 6.3.16 constraint: a structure with a nested array of const is not modifiable */
struct i { const int a[2]; };
struct s { int b; struct i m[2]; };
void f(struct s *p, struct s *q) { *p = *q; }
