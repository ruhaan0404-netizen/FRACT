# nested

- Source: `targets/toy/nested/target.cpp`
- Bug location: `target()`, `targets/toy/nested/target.cpp:20`
- Bug type: `stack-buffer-overflow`
- Trigger condition: `size >= 9`, `data[0..7]` equal `{0x46, 0x91, 0x2A, 0xD4, 0x55, 0x0E, 0x7B, 0xC3}` (8 nested checks), and `data[8] >= 8`.
- Expected difficulty: easy for coverage-guided fuzzers; impossible within short timeouts for blind fuzzers
- Why this difficulty: Each nested `if` exposes a fresh coverage edge, allowing corpus-based fuzzers to solve the 8-byte prefix one byte at a time rather than at `2^-64` probability.
- Minimal crashing input: 9 bytes (`46 91 2a d4 55 0e 7b c3 fb`, observed from libFuzzer trial)
- Notes: Seed in `seeds/init.bin` is 9 zero bytes (`00` × 9), matching none of the 8 constants.
