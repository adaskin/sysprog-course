// hog.c: a "tool" that eats memory until malloc fails (RLIMIT_AS demo).
// Safety stop at 512 MB: 🍎 macOS does not enforce RLIMIT_AS, and we do not
// want a demo to eat the lecturer's laptop.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define STOP_MB 512
int main(void) {
    size_t mb = 0;
    for (;;) {
        char *p = malloc(1 << 20);
        if (!p) { printf("malloc failed after %zu MB\n", mb); return 1; }
        memset(p, 1, 1 << 20);          // touch it, so it is really used
        if (++mb == STOP_MB) {
            printf("got %d MB: the memory limit is NOT enforced here\n", STOP_MB);
            return 2;
        }
    }
}
