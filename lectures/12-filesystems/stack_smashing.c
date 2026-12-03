/* stack_smashing.c - what happens when input overflows a stack buffer.
 * usage: echo 123456789012345678901234567890 | ./stack_smashing
 *
 * `in` holds 9 chars + '\0'. fscanf("%s") has no length limit, so a longer
 * word writes past `in` into whatever lies next to it on the stack
 * (often `out`, or the saved return address).
 *
 * What you will see depends on the compiler and OS:
 *  - Linux + gcc (Ubuntu enables -fstack-protector by default):
 *        *** stack smashing detected ***: terminated   (SIGABRT)
 *  - macOS + clang: "Abort trap: 6", or `out` silently changes, or
 *    "zsh: trace trap" / "illegal hardware instruction". clang may order the
 *    two arrays differently, so `out` is not always the one overwritten.
 *  - build with  make CFLAGS="-g -fno-stack-protector"  to see the raw bug,
 *    and with    -fsanitize=address  (gcc or clang) to get a clear report.
 *
 * Fix: limit the read, e.g. fscanf(stdin, "%9s", in), or use fgets().
 */
#include <stdio.h>
#include <string.h>

int main(void)
{
    char out[10];
    char in[10];

    memset(out, '-', sizeof out);   /* known contents: "---------" */
    out[0] = 'a';
    out[9] = '\0';

    if (fscanf(stdin, "%s", in) != 1)   /* BUG on purpose: no width */
        return 1;

    printf("in  = %s\n", in);
    printf("out = %s\n", out);      /* "a--------" unless it was overwritten */
    return 0;
}
