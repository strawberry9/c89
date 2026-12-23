/* 6.8.1 constraint: no cast in #if (int is replaced by 0) */
#if (int)1
#endif
int x;
