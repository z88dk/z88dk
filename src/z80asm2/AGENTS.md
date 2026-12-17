# z80asm2 agent instructions

## Fixture-based parser tests

For new parser tests and when converting inline parser tests, use three files
per numbered case, sharing the same base name:

- `t/parse_<topic>_NN.t`: Perl test driver.
- `t/input/parse_<topic>_NN.asm`: assembler input.
- `t/expected/parse_<topic>_NN.txt`: expected merged output.

Follow `t/parse_02.t` for the driver. Derive `$dir` and `$self` from `$0`,
invoke `$z80asm -d5 $dir/input/$self.asm`, compare with
`$dir/expected/$self.txt`, then call `unlink_testfiles()` and `done_testing()`.
Use `capture_ok` for successful inputs and `capture_nok` for inputs expected to
fail; both check the exit status and compare the entire captured output.

Preserve all original scenarios and assertions when converting tests, including
aliases, expression ordering, diagnostics, and recovery after errors. Cases may
share a fixture when their behavior remains independently observable; keep
end-of-file and other state-sensitive cases separate. Remove the old inline
driver only after its coverage has been transferred.

Golden files must contain the complete output for the fixture, including paths,
line numbers, and diagnostics. Normalize the assembler version to
`00000-hhhhhhhh-00000000`, as `check_text_file` does, and use a final newline.
Review captured output against the intended behavior rather than blindly
accepting regressions as the new expectation.

Run the relevant numbered drivers from this directory. Clear `DEVELOPER` and
`DEBUG` to avoid developer-mode side effects and interactive diff windows.
For example, in the MSYS shell when using the local Windows executable:

```sh
env -u DEVELOPER -u DEBUG TARGET_EXE=./z88dk-z80asm2.exe perl -S prove t/parse_float_*.t
```

Use the appropriate local executable or `TARGET_EXE` for other environments.
`t/testlib.pl` requires `dos2unix` and the project's Perl test dependencies.
