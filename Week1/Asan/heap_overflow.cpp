// heap_overflow.cpp - writes past the end of a malloc'd array.
// Usage: ./heap_overflow [index]     (default index = 10, one past the end)
#include <cstdio>
#include <cstdlib>

int main(int argc, char** argv) {
    int n = 10;
    int* a = (int*)malloc(n * sizeof(int));          // valid indices: 0..9
    int i = argc > 1 ? atoi(argv[1]) : n;            // n is one past the end
    a[i] = 42;                                       // BUG when i >= n
    printf("wrote a[%d]\n", i);
    free(a);
    return 0;
}
