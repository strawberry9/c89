/* 6.7.1 constraint: function type inherited from a typedef */
typedef int F(void);
F f { return 0; }
