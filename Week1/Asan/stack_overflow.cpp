// stack_overflow.cpp - writes past the end of a local array.
// Usage: ./stack_overflow [index]    (default index = 16, one past the end)
#include <cstdio>
#include <cstdlib>

int main(int argc, char** argv) {
    char buf[16];                                    // valid indices: 0..15
    int i = argc > 1 ? atoi(argv[1]) : 16;
    buf[i] = 'X';                                    // BUG when i >= 16
    printf("wrote buf[%d]\n", i);
    return 0;
}
