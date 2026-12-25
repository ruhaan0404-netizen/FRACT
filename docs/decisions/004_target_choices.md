# Decision 004: Benchmark Target Choices

- **Week 1 packet parser (`parser_bug1..3`):** Preserved as three independent memory-safety targets (`stack-buffer-overflow`, `heap-use-after-free`, `heap-buffer-overflow`) with known minimized reproducers.
- **Toy targets (`targets/toy/`):** Four self-contained targets built from identical `target.cpp` sources under both libFuzzer and AFL++ (`-g -O1` + ASan):
  - `magic_value`: 32-bit exact header check (`"FRAC"`) gating a stack overflow.
  - `checksum`: 16-bit polynomial checksum over payload gating a heap overflow.
  - `nested`: 8 sequential byte conditions gating a stack OOB write.
  - `callchain`: 6-deep `noinline` call chain gating a heap overflow.
- **Real-world targets (`targets/fuzzer_test_suite/`):** Cloned from Google's `fuzzer-test-suite`; 3 small-dependency targets selected based on clean buildability on Ubuntu 24.04 / Clang 18 (documented in `targets/fuzzer_test_suite_notes.md`).
