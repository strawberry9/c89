/* 6.8.3 syntax: variadic macros do not exist in C89 (after a named parameter) */
#define A(a, ...) a
int x;
