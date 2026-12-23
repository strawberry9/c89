/* 6.3.16 constraint: an array is not a modifiable lvalue */
void f(void) { int a[2], b[2]; b[0] = 0; a = b; }
