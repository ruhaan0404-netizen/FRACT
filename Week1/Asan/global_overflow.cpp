// global_overflow.cpp - writes past the end of a global array.
// Usage: ./global_overflow [index]   (default index = 8, one past the end)
#include <cstdio>
#include <cstdlib>

int table[8];                                        // valid indices: 0..7

int main(int argc, char** argv) {
    int i = argc > 1 ? atoi(argv[1]) : 8;
    table[i] = 7;                                    // BUG when i >= 8
    printf("wrote table[%d]\n", i);
    return 0;
}
