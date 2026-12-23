# test/suites/matrix — BENCH_MATRIX workflow

`../gen_bench_matrix3.py` is the full matrix generator. It measures 38 benchmarks
across 12 CPUs and prints the compiler columns as a box table.

The generator expects a built tree. It sets `ZCCCFG` and adds `bin/` to `PATH`.
Set `MX_TMP` to choose its temporary directory.

## Generate a snapshot

From the repository root, run:

```sh
python3 test/suites/gen_bench_matrix3.py > /tmp/BENCH_MATRIX.table
```

Pass benchmark names to measure a subset.

## Recorded results

Results are not committed here. They are recorded in the
[z88dk-bench](https://github.com/z88dk/z88dk-bench) repository with
`../bench_history.py`; its README has the commands.
