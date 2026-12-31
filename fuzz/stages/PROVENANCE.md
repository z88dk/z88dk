# Seed corpus

Seeds are copies under gitignored `fuzz/stages/corpus/seeds/`. Individual files are capped at 8192 bytes. Generated or huge inputs above that cap are skipped. Identical file contents are stored once.

Kept: 1275

By top directory:

- `examples`: 293
- `fuzz`: 1
- `libsrc`: 1
- `src`: 2
- `test`: 978

Skips:

- empty: 0
- filtered_tree: 1198
- nul: 0
- oserror: 0
- oversize: 167

Sources walked: `examples/`, `test/`, `src/**/test*/`, `libsrc` files whose path contains `test`. One synthesized `int main(void)` seed is included for calibration.
Commit: `3a13acdff6d314f3e9327482a40c81fe5b29676b`
