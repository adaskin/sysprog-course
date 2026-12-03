/* hijack.c - overwrite the saved return address (classic stack smashing).
 *
 * Linux x86-64 only, and only with the protections turned OFF:
 *   make hijack        (-O0 -fno-stack-protector -no-pie)
 *   ./hijack_payload.sh | ./hijack
 *
 * read() copies up to 64 bytes into a 16-byte buffer. Bytes 16..23 overwrite
 * the saved frame pointer (rbp), bytes 24..31 overwrite the return address.
 * When vulnerable() returns, the CPU jumps to never_called().
 *
 * With the default flags (stack protector, PIE + ASLR) the same input gives
 * "*** stack smashing detected ***" or a crash instead.
 * 🍎 macOS arm64: the return address goes in register x30 and is signed
 *    with pointer authentication (PAC) on Apple's own code, and PIE cannot
 *    be turned off, so this demo does not work there. Use stack_smashing.c
 *    from lecture 12 and overflow_flag.c instead.
 */
#include <stdio.h>
#include <unistd.h>

void never_called(void)
{
    static const char msg[] = "😱 never_called() is running!\n";
    write(1, msg, sizeof msg - 1);  /* write + _exit: no stack needed */
    _exit(42);
}

void vulnerable(void)
{
    char buf[16];
    static ssize_t n;               /* static: keeps buf next to rbp */
    n = read(0, buf, 64);           /* BUG on purpose: 64 > sizeof buf */
    printf("read %zd bytes\n", n);
}

int main(void)
{
    printf("never_called is at %p\n", (void *)never_called);
    fflush(stdout);
    vulnerable();
    printf("returned normally\n");
    return 0;
}
