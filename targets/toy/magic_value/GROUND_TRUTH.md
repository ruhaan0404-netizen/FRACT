# magic_value

- Source: `targets/toy/magic_value/target.cpp`
- Bug location: `target()`, `targets/toy/magic_value/target.cpp:19`
- Bug type: `stack-buffer-overflow`
- Trigger condition: Input length >= 6, bytes `0..3` equal `0x46 0x52 0x41 0x43` (`"FRAC"`), `n = data[4] > 8`, and `size >= 5 + n`.
- Expected difficulty: medium (hard for blind fuzzing / plain AFL++ without CmpLog; easy for libFuzzer with `trace-cmp` value profiling)
- Why this difficulty: The 32-bit `magic == 0x43415246u` check collapses 4 bytes into a single branch (`2^-32` blind probability). Coverage-guided value profiling (`trace-cmp`) leaks the constant, whereas plain edge coverage without comparison instrumentation stalls.
- Minimal crashing input: Found 37-byte crash (`46 52 41 43 1c ...`), minimal 14 bytes (`46 52 41 43 09` + 9 bytes)
- Notes: Seed in `seeds/init.bin` is `TEST\x03abc` (8 bytes), valid format with wrong magic and safe length.
