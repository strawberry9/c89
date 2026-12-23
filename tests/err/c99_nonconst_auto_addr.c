/* 6.5.7 constraint: address of an automatic object is not constant in a brace-enclosed initializer */
int f(void) { int n = 1; int *a[1] = { &n }; return *a[0]; }
