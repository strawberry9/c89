/* 6.3.3.4 constraint: sizeof an array of unknown size */
extern int a[];
unsigned long n(void) { return sizeof a; }
