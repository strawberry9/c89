/* 6.5.7 constraint: brace-enclosed initializers must be constant even for automatic unions */
int f(int n) { union { int a; char c; } x = { n }; return x.a; }
