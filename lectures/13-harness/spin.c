// spin.c: a "tool" stuck in an infinite loop (RLIMIT_CPU demo).
int main(void) { for (volatile unsigned long i = 0;; i++) ; }
