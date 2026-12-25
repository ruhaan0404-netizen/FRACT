# Decision 001: Runner Config Format (`eval/configs/*.json`)

- **Format:** JSON parsed via `nlohmann/json`.
- **Required fields:** `target`, `fuzzer` (`"aflpp"` or `"libfuzzer"`), `seeds`, `timeout_seconds`, `trials`, `cpus`, `output_dir`.
- **Optional / fuzzer-specific fields:** `name`, `target_name`, `seed_base` (default `1`), `stop_on_crash` (default `true`), `aflpp.{memory_limit, bench_until_crash, asan_options, extra_args}`, `libfuzzer.extra_args`.
- **Explicitness rule:** Fuzzer flags that affect fairness (`-m none`, `ASAN_OPTIONS=abort_on_error=1:symbolize=0:detect_leaks=0`, `AFL_BENCH_UNTIL_CRASH=1`) are stored in the config and serialized into `<output_dir>/metadata.json` alongside hostname, CPU count, timestamp, and git commit.
