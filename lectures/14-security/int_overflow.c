/* int_overflow.c - a size computation that wraps around.
 * usage: ./int_overflow
 *
 * malloc(count * size) with a huge count wraps to a tiny number. malloc
 * succeeds, and the loop that writes `count` items overflows the heap.
 * We only PRINT the sizes here; we do not write past the buffer.
 *
 * Fixes:
 *   - calloc(count, size)        checks the multiplication for you
 *   - __builtin_mul_overflow     (gcc + clang, also on macOS)
 *   - C23: ckd_mul(&r, a, b) from <stdckdint.h> (gcc 14+, clang 18+)
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

int main(void)
{
    size_t count = SIZE_MAX / 4 + 2;    /* e.g. from a file header */
    size_t size  = sizeof(uint32_t);

    size_t bytes = count * size;        /* BUG: wraps around */
    printf("count = %zu, size = %zu\n", count, size);
    printf("count * size = %zu bytes  (wrapped!)\n", bytes);

    size_t checked;
    if (__builtin_mul_overflow(count, size, &checked))
        printf("__builtin_mul_overflow: overflow detected, refusing\n");

    void *p = calloc(count, size);      /* returns NULL, sets errno */
    printf("calloc(count, size) = %p\n", p);
    free(p);
    return 0;
}
