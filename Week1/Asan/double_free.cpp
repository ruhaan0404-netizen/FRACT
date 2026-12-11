// double_free.cpp - frees the same pointer twice.
#include <cstdlib>

int main() {
    char* p = (char*)malloc(32);
    free(p);
    free(p);                                         // BUG: already freed
    return 0;
}
