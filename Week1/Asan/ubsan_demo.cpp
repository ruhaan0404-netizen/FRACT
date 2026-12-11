// ubsan_demo.cpp - three kinds of undefined behavior that UBSan reports.
// Usage: ./ubsan_demo <0|1|2>
#include <climits>
#include <cstdio>
#include <cstdlib>

int main(int argc, char** argv) {
    int which = argc > 1 ? atoi(argv[1]) : 0;
    if (which == 0) {
        int x = INT_MAX;
        x += argc;                                   // signed integer overflow
        printf("x = %d\n", x);
    } else if (which == 1) {
        int shift = 30 + argc;                       // 32 with one argument: too large for int
        printf("1 << %d = %d\n", shift, 1 << shift); // shift exponent out of range
    } else {
        int* p = nullptr;
        printf("*p = %d\n", *p);                     // null pointer dereference
    }
    return 0;
}
