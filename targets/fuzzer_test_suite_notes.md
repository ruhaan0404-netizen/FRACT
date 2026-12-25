# fuzzer-test-suite Target Selection (Week 2 B1 Step 5)

Cloned into `targets/fuzzer_test_suite/` (git-ignored) from `https://github.com/google/fuzzer-test-suite.git`.

## Selected Targets (3)

On this machine (`autoconf`, `automake`, `libtoolize`, and `svn` are not installed), autotools/SVN-based targets (`c-ares-CVE-2016-5180`, `pcre2-10.00`, `libxml2-v2.9.2`) cannot run their `build.sh` without installing autotools. The three targets below build cleanly with `clang`/`make` only and cover C, C++, and modern C++14 codebases:

| Target | Build method | Known bug / OSS-Fuzz issue | Seed corpus | Runs on machine? |
|---|---|---|---|---|
| `sqlite-2016-11-14` | `sqlite3.c` + `ossfuzz.c` compiled directly (self-contained in repo; no external clone needed) | OSS-Fuzz #199 / #171 (`heap-use-after-free` in `exprAnalyze`, `sqlite3.c:127734`), #397 (leak) | Empty / SQL seed (`sql.dict` provided) | Yes: both libFuzzer (`sqlite-2016-11-14-fsanitize_fuzzer`) and AFL++ (`sqlite-2016-11-14_aflpp`) reproduce `crash-0adc497ccfcc1a4d5e031b735c599df0cae3f4eb`. |
| `re2-2014-12-09` | `re2` commit `499ef7ef` built via `make obj/libre2.a` (`-std=gnu++14`) + `target.cc` | 8-byte write `heap-buffer-overflow` in `re2::NFA::Search` (`re2/nfa.cc:532`) + DFA OOM print | Minimal regex seed | Yes: both libFuzzer (`re2-2014-12-09_libfuzzer`) and AFL++ (`re2-2014-12-09_aflpp`) reproduce `crash-a23ed2a04358b9c070c603a5af6ae2b34598664a`. |
| `json-2017-02-12` | `nlohmann/json` commit `b04543ec` (`-std=c++14`) + `test/src/fuzzer-parse_json.cpp` | OSS-Fuzz #641: assertion failure `s1 == s2` in `fuzzer-parse_json.cpp:50` | `targets/fuzzer_test_suite/json-2017-02-12/seeds` | Yes: both libFuzzer (`json-2017-02-12_libfuzzer`) and AFL++ (`json-2017-02-12_aflpp`) reproduce `crash-1bd4fa4c5ddced4506c67dbe92e14ea7aa1bd47d`. |

## Notes on Dropped Candidates

- `c-ares-CVE-2016-5180`, `libxml2-v2.9.2`, `pcre2-10.00`: skipped because `autoconf` / `automake` / `libtoolize` / `svn` are not installed on this environment.
- Build helper script: `scripts/build_fts.sh`.
