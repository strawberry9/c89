/* 6.3.4 constraint: cast to a union type */
union u { int i; float f; };
void g(union u);
void f(int a) { g((union u)a); }
