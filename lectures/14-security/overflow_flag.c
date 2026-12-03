/* overflow_flag.c - a buffer overflow changes a variable next to it.
 * usage: ./overflow_flag alice          -> is_admin = 0
 *        ./overflow_flag AAAAAAAAAAAA   -> is_admin = 1094795585 (0x41414141)
 *
 * `name` and `is_admin` sit next to each other inside one struct, so the
 * layout is the same on every compiler: 8 bytes of name, then the int.
 * strcpy() does not know how big `name` is. It copies until '\0'.
 *
 * Try it with:
 *   make overflow_flag                 (-O0: the bug happens silently)
 *   make overflow_flag_fortify         (-O2 -D_FORTIFY_SOURCE=2:
 *                                        "buffer overflow detected", abort)
 *   make overflow_flag_asan            (AddressSanitizer report)
 * 🍎 macOS: same results with clang; fortify is on by default in Apple's
 *    SDK at -O1+, so -O2 builds abort with "trace trap" / "Abort trap: 6".
 *
 * Fix: snprintf(u.name, sizeof u.name, "%s", argv[1]);  (truncates)
 */
#include <stdio.h>
#include <string.h>

struct user {
    char name[8];
    int  is_admin;
};

int main(int argc, char *argv[])
{
    struct user u = { .name = "", .is_admin = 0 };

    if (argc < 2) {
        fprintf(stderr, "usage: %s NAME\n", argv[0]);
        return 1;
    }
    strcpy(u.name, argv[1]);            /* BUG on purpose: no length check */

    printf("name     = %.8s\n", u.name);
    printf("is_admin = %d\n", u.is_admin);
    if (u.is_admin)
        printf("🔓 welcome, admin!\n");
    return 0;
}
