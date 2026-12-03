/* use_after_free.c - reading memory after free() (and a double free).
 * usage: ./use_after_free         -> often prints old data: looks "fine" 😬
 *        ./use_after_free_asan    -> "heap-use-after-free" report
 *
 * 🍎 macOS: ASan works with Apple clang (-fsanitize=address). Valgrind
 *    does not run on Apple Silicon; `leaks --atExit -- ./prog` finds leaks.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void)
{
    char *name = malloc(16);
    strcpy(name, "alice");
    free(name);

    char *other = malloc(16);           /* may reuse the same block */
    strcpy(other, "mallory");

    printf("name = %s\n", name);        /* BUG on purpose: use after free */
    free(other);
    return 0;
}
