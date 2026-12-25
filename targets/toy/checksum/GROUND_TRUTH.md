# checksum

- Source: `targets/toy/checksum/target.cpp`
- Bug location: `target()`, `targets/toy/checksum/target.cpp:30`
- Bug type: `heap-buffer-overflow`
- Trigger condition: `len = data[0] > 16`, `size >= 3 + len`, and `data[1..2]` (little-endian `uint16_t`) equals `compute_checksum(data + 3, len)` (`sum = 0x1357; for b: sum = (sum * 31) ^ b`).
- Expected difficulty: hard
- Why this difficulty: Any mutation to `payload` or `len` invalidates the 16-bit checksum (`1/65536` chance per length), and `trace-cmp` only sees the computed hash rather than a static magic value.
- Minimal crashing input: Found 24-byte crash (`11 15 15 15 15 01 00 2a a1 15 15 15 02 0d 69 1f 15 15 15 63 15 15 15 15`, `len=17`), minimal 20 bytes (`len=17` + 2-byte checksum + 17 payload bytes)
- Notes: Seed in `seeds/init.bin` has `len = 4`, payload `"abcd"`, and its valid checksum so the fuzzer starts on a valid packet.
