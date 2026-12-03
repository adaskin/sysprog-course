/* format_string.c - never pass user input as the format string.
 * usage: ./format_string hello
 *        ./format_string '%p %p %p %p'    -> prints values from the stack
 *
 * printf(s) treats s as a FORMAT: each %p reads one more "argument" that
 * was never passed, i.e. registers and stack memory. %n would even WRITE.
 * The compiler warns: -Wformat-security (on in -Wall with clang;
 * add -Wformat=2 with gcc).
 * Fix: printf("%s", s);  or  fputs(s, stdout);
 */
#include <stdio.h>

int main(int argc, char *argv[])
{
    if (argc < 2)
        return 1;
    printf("bad : ");
    printf(argv[1]);                    /* BUG on purpose */
    printf("\ngood: %s\n", argv[1]);
    return 0;
}
