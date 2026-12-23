/* 6.8.1 syntax: extra tokens after #ifdef identifier */
#define A
#ifdef A B
#endif
int x;
