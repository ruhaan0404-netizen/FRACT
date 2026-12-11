// use_after_free.cpp - reads memory after it has been freed.
#include <cstdio>
#include <cstdlib>

int main() {
    int* p = (int*)malloc(4 * sizeof(int));
    p[0] = 123;
    free(p);                                         // memory is released here
    printf("p[0] = %d\n", p[0]);                     // BUG: p is dangling
    return 0;
}
