// mean.c: a tiny program with a bug for the agent to fix.
#include <stdio.h>

double mean(const int *a, int n) {
    int sum = 0;
    for (int i = 1; i < n; i++)     // BUG: skips a[0]
        sum += a[i];
    return (double)sum / n;
}

int main(void) {
    int a[] = { 2, 4, 6 };
    double m = mean(a, 3);
    if (m != 4.0) {
        printf("FAIL: mean = %g, expected 4\n", m);
        return 1;
    }
    printf("PASS\n");
    return 0;
}
