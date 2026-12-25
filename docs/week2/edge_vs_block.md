# Concept Understanding 3: Edge Coverage vs. Block Coverage

Files:
- `docs/week2/edge_vs_block/target.cpp`
- `docs/week2/edge_vs_block/driver.cpp`

## 1. Prediction (Before Running)

- **Blocks visited on Path 1 (`even`, `0x02`):** `target` entry/loop blocks, `then` branch (`B()`), `B()`, `else` branch (`C()`), `C()`, loop exit.
- **Blocks visited on Path 2 (`odd`, `0x03`):** `target` entry/loop blocks, `else` branch (`C()`), `C()`, `then` branch (`B()`), `B()`, loop exit.
- **Same set of blocks?** **Yes.** Both inputs execute `B()` once and `C()` once through the same dispatch loop, so the set of non-zero block counters is identical.
- **Edges/transitions taken:**
  - Path 1 takes `loop_head -> B_branch` first and `loop_latch -> C_branch` second (`... -> B -> ... -> C -> ...`).
  - Path 2 takes `loop_head -> C_branch` first and `loop_latch -> B_branch` second (`... -> C -> ... -> B -> ...`).
- **Same set of edges?** **No.** The control-flow transitions `(prev_guard, current_guard)` differ.

## 2. Observed Results

### Block/Counter Coverage (`-fsanitize-coverage=inline-8bit-counters`)

```text
Total instrumented counter slots in target.cpp: 8
Path 1 (even 0x02) non-zero counters: 0 1 2 4 5 6 7
Path 2 (odd  0x03) non-zero counters: 0 1 2 4 5 6 7
Identical block set? YES
```

### Guard Trace & Edge Pairs (`-fsanitize-coverage=trace-pc-guard`)

```text
Path 1 (even 0x02) guard sequence: 3 6 1 8 7 2 8 5
Path 1 (even 0x02) edge pairs: (1->8) (2->8) (3->6) (6->1) (7->2) (8->5) (8->7)
Path 2 (odd  0x03) guard sequence: 3 7 2 8 6 1 8 5
Path 2 (odd  0x03) edge pairs: (1->8) (2->8) (3->7) (6->1) (7->2) (8->5) (8->6)
Identical edge-pair set? NO
```

(Guards: `1 = B()`, `2 = C()`, `3 = target() entry`, `6 = B() branch`, `7 = C() branch`, `8 = loop merge/check`, `5 = target() exit`.)

CFG generated via `clang++ -S -emit-llvm -O0 target.cpp -o target.ll && opt -passes=dot-cfg -disable-output target.ll` (`._Z6targetPKhm.dot`, `._Z1Bv.dot`, `._Z1Cv.dot`).

## 3. Explanation

Block coverage (`inline-8bit-counters`) failed to distinguish the two inputs because both paths hit the exact same set of 7 basic-block counters (`{0, 1, 2, 4, 5, 6, 7}`). In contrast, recording the `trace-pc-guard` sequence and consecutive `(prev, curr)` pairs clearly separated them: Path 1 traversed `(3->6)` and `(8->7)` (`B()` before `C()`), whereas Path 2 traversed `(3->7)` and `(8->6)` (`C()` before `B()`).

Edge coverage is a stronger signal for a fuzzer because execution order and state transitions matter just as much as which functions ran. A block-only fuzzer would discard Path 2 as "no new coverage" once Path 1 is in the corpus, missing order-dependent bugs. A classic real-world example is **use-after-free** (as in Week 1's `handle_session`): `Open -> Write -> Close` visits the exact same three handler blocks as `Open -> Close -> Write`, yet only the latter triggers a `heap-use-after-free`.

*(Note on hit-count bucketing & path explosion: AFL-style fuzzers also bucket edge hit counts because visiting an edge once vs. 64 times inside a loop can overflow a fixed buffer without adding new edges; full path coverage is avoided because loops generate exponentially many paths.)*
