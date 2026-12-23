/* 6.4 constraint: no function call in a constant expression */
int g(void);
enum e { A = g() };
