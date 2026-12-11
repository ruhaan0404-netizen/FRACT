// parser.cpp - a small packet-stream parser with three optional, independent bugs.
// Build with at most one of:  -DBUG_STACK   -DBUG_UAF   -DBUG_HEAP
// With none of them defined the parser is bug-free (used as a control).
#include "parser.h"
#include <cstdlib>
#include <cstring>

volatile uint32_t g_sink;   // stops the compiler from deleting work whose result is "unused"

namespace {

constexpr uint8_t MAGIC = 0xA5;
enum : uint8_t { T_NAME = 0x01, T_SESSION = 0x02, T_RECORD = 0x03 };

struct Session { uint32_t id; char data[28]; };

// Per-call state, so every call to parse_stream starts clean (deterministic).
struct State {
    Session* sess = nullptr;
    bool dead = false;   // BUG_UAF build only: sess was freed but the pointer was kept
};

// Type 0x01: copy a name into a 16-byte stack buffer.
void handle_name(const uint8_t* p, size_t len) {
    char name[16];
    size_t n = len;
#ifndef BUG_STACK
    if (n > sizeof(name) - 1) n = sizeof(name) - 1;     // fix: clamp to the buffer
#endif
    memcpy(name, p, n);                                 // BUG_STACK: n can be up to 255
    name[n] = '\0';
    g_sink = g_sink + (uint8_t)name[0];
}

// Type 0x02: session commands. payload[0] = 'O'pen, 'C'lose or 'W'rite.
void handle_session(State& st, const uint8_t* p, size_t len) {
    if (len == 0) return;
    switch (p[0]) {
    case 'O':
        if (!st.sess) {
            st.sess = (Session*)malloc(sizeof(Session));
            memset(st.sess, 0, sizeof(Session));
            st.dead = false;
        }
        break;
    case 'C':
#ifdef BUG_UAF
        if (st.sess && !st.dead) { free(st.sess); st.dead = true; }   // BUG: pointer left dangling
#else
        if (st.sess) { free(st.sess); st.sess = nullptr; }            // fix: clear the pointer
#endif
        break;
    case 'W':
        if (st.sess) st.sess->id = (len > 1) ? p[1] : 0;              // write after close = UAF
        break;
    }
}

// Type 0x03: payload[0] = capacity, rest = data to store in a heap buffer of that capacity.
void handle_record(const uint8_t* p, size_t len) {
    if (len < 2) return;
    size_t cap = p[0];
    if (cap == 0) return;
    size_t n = len - 1;
    uint8_t* buf = (uint8_t*)malloc(cap);
#ifndef BUG_HEAP
    if (n > cap) n = cap;                               // fix: never copy more than cap
#endif
    memcpy(buf, p + 1, n);                              // BUG_HEAP: n can exceed cap
    g_sink = g_sink + buf[0];
    free(buf);
}

}  // namespace

int parse_stream(const uint8_t* data, size_t size) {
    State st;
    int handled = 0;
    size_t pos = 0;
    while (pos + 3 <= size) {
        if (data[pos] != MAGIC) break;                  // lost sync
        uint8_t type = data[pos + 1];
        size_t len = data[pos + 2];
        if (pos + 3 + len > size) break;                // truncated packet
        const uint8_t* p = data + pos + 3;
        switch (type) {
            case T_NAME:    handle_name(p, len);        break;
            case T_SESSION: handle_session(st, p, len); break;
            case T_RECORD:  handle_record(p, len);      break;
            default: break;                             // unknown type: skip
        }
        handled++;
        pos += 3 + len;
    }
    if (st.sess && !st.dead) free(st.sess);             // no leaks (they would be reported)
    return handled;
}
