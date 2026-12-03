/* safe_input.c - the boring, correct way to read and copy strings in C.
 * usage: printf 'a-very-long-user-name\n42\n' | ./safe_input
 *
 *  - fgets(buf, sizeof buf, ...)  never writes past buf
 *  - snprintf(dst, sizeof dst, "%s", src)  always terminates, truncates
 *    (strlcpy does the same: macOS/BSD, and glibc 2.38+)
 *  - strtol + errno + end pointer instead of atoi (atoi cannot report errors)
 *  - memset_explicit (C23) / explicit_bzero / memset_s to wipe secrets:
 *    a plain memset before free() may be removed by the optimizer.
 */
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int read_int(const char *s, int *out)
{
    char *end;
    errno = 0;
    long v = strtol(s, &end, 10);
    if (errno != 0 || end == s || (*end != '\0' && *end != '\n') ||
        v < INT_MIN || v > INT_MAX)
        return -1;
    *out = (int)v;
    return 0;
}

int main(void)
{
    char line[64];
    char name[8];

    if (!fgets(line, sizeof line, stdin))           /* bounded read */
        return 1;
    line[strcspn(line, "\n")] = '\0';

    int n = snprintf(name, sizeof name, "%s", line); /* bounded copy */
    printf("name = \"%s\"%s\n", name,
           (size_t)n >= sizeof name ? "  (truncated)" : "");

    int age;
    if (!fgets(line, sizeof line, stdin) || read_int(line, &age) != 0) {
        fprintf(stderr, "age: not a valid int\n");
        return 1;
    }
    printf("age  = %d\n", age);
    return 0;
}
