/* 6.6.6.2 constraint: continue in a switch outside a loop */
void f(int a) { switch (a) { case 1: continue; } }
