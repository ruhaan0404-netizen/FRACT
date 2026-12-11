// intra_object.cpp - overflow between members of the SAME struct.
// ASan does not detect this: both members live inside one valid allocation.
// Usage: ./intra_object [count]      (default 12 bytes written into an 8-byte name)
#include <cstdio>
#include <cstdlib>

struct Account {
    char name[8];
    int  is_admin;                                   // sits right after name
};

int main(int argc, char** argv) {
    Account a = {"bob", 0};
    int count = argc > 1 ? atoi(argv[1]) : 12;
    for (int i = 0; i < count; i++) a.name[i] = 'A'; // BUG when count > 8
    printf("is_admin = %d\n", a.is_admin);           // should still be 0
    return 0;
}
