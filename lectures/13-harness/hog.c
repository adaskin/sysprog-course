// hog.c: a "tool" that eats memory until malloc fails (RLIMIT_AS demo).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(void) {
    size_t mb = 0;
    for (;;) {
        char *p = malloc(1 << 20);
        if (!p) { printf("malloc failed after %zu MB\n", mb); return 1; }
        memset(p, 1, 1 << 20);          // touch it, so it is really used
        mb++;
    }
}
