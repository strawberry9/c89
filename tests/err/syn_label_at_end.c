/* 6.6.1 syntax: a label must be followed by a statement */
void f(int a) { if (a) goto end; a = 1; end: }
