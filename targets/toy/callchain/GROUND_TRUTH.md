# callchain

- Source: `targets/toy/callchain/target.cpp`
- Bug location: `sink_write()`, `targets/toy/callchain/target.cpp:11`
- Bug type: `heap-buffer-overflow`
- Trigger condition: `target` -> `stage1_parse` (`data[0]==0xAA`) -> `stage2_validate` (`data[1]==0x55`) -> `stage3_dispatch` (`data[2]==0x11`) -> `stage4_transform` (`data[3]==0x22`) -> `stage5_commit` (`data[4]==0x77`, `n=data[5] > 12`, `size >= 6 + n`) -> `sink_write`.
- Expected difficulty: easy-medium
- Why this difficulty: Each of the 5 `noinline` stages guards one byte before calling the next function, creating a 6-deep call chain (`target` through `sink_write`) that coverage-guided fuzzers unlock incrementally.
- Minimal crashing input: Found 34-byte crash (`aa 55 11 22 77 11` + 28 bytes `0x31`), minimal 19 bytes (`aa 55 11 22 77 0d` + 13 payload bytes)
- Notes: Seed in `seeds/init.bin` is 8 zero bytes (`00` × 8). Functions are marked `__attribute__((noinline))` so the call graph is preserved for Week 3–9 analysis.
