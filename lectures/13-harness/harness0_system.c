// harness0_system.c: the lazy harness. DO NOT SHIP THIS.
// The model's text goes straight to /bin/sh. Try:
//   ./harness0_system 'ls; echo pwned > /tmp/pwned'
#include <stdio.h>
#include <stdlib.h>
int main(int argc, char *argv[]) {
    if (argc < 2) { fprintf(stderr, "usage: %s 'model action'\n", argv[0]); return 2; }
    printf("running: %s\n", argv[1]);
    int status = system(argv[1]);     // fork + exec("/bin/sh", "-c", action) + wait
    printf("status: %d\n", status);   // no timeout, no limits, no workspace, no log
    return 0;
}
