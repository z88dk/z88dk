#!/usr/bin/env python3
"""Regression checks for the generator defects found in the grammar review.

Each check fails closed:
- generated programs do not partial-store a union
- every hex `u` constant is cast to uint32_t or uint64_t
- constant folding stays inside the deletable region and keeps 32-bit width
- the 16-bit model rejects a narrow shift and a one-byte union store

Set Z88DK_FUZZ_BIN to a fresh toolchain to also compile the 32-bit shift probe.
Ticks is FUZZ_TICKS, then fuzz/foundations/build-asan/bin/z88dk-ticks, then
bin/z88dk-ticks, then PATH. If none of those exist, the probe is skipped.
"""

from __future__ import annotations

import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

import re

import cause
import gen
import minimize
import screen

_STORE = re.compile(r"pun\.(?:b|h)\s*\[[^\]]*\]\s*=(?!=)")

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]

_PARTIAL = "pun.b[0] = ((uint8_t)state);\n    state = pun.w;\n"
_NARROW = "state = (0x0001u << 20);\n"
_WIDE = "state = (((uint32_t)0x00000001u) << 20);\n"


def fail(message: str) -> None:
    print(message, file=sys.stderr)
    raise SystemExit(1)


def check_generator() -> None:
    for seed in list(range(2000)) + [2**32 - 1]:
        src = gen.generate(seed)
        if screen.target_width_screen(src) != "ok":
            fail(f"seed {seed} failed the 16-bit screen")
        if _STORE.search(src):
            fail(f"seed {seed} stores through a narrow union member")
        if "((uint32_t)0x" not in src:
            fail(f"seed {seed} has no uint32_t hex constant")


def _program(region: str, global_line: str = "static uint32_t g_keep = ((uint32_t)0xba14b8afu);") -> str:
    return (
        "#include <stdint.h>\n"
        f"{global_line}\n"
        "int main(void) {\n"
        "    uint32_t state;\n"
        "    state = ((uint32_t)0u);\n"
        "/* BEGIN-REGIONS */\n"
        "/*R*/\n"
        f"{region}"
        "/* END-REGIONS */\n"
        "    return (int)state;\n"
        "}\n"
    )


def check_fold() -> None:
    src = _program("state = (((uint32_t)0xba14b8afu) << 20);\n")
    folded = minimize._fold_constants(src, lambda _trial: True)
    if "0xba14b8afu" in folded.split("/* BEGIN-REGIONS */", 1)[-1]:
        fail("region constant was not folded")
    if "((uint32_t)0u)" not in folded and "((uint32_t)1u)" not in folded:
        fail(f"fold dropped the uint32_t cast: {folded}")
    if "1u <<" in folded or "(1u <<" in folded or "0x0001u" in folded:
        fail("fold narrowed a 32-bit constant to a bare u literal")
    if "0xba14b8afu" not in folded.split("/* BEGIN-REGIONS */", 1)[0]:
        fail("fold changed a constant outside the deletable region")
    bare = _program("state = (0xba14b8afu << 4);\n", global_line="static uint32_t g_keep = 1;")
    widened = minimize._fold_constants(bare, lambda trial: "uint32_t)1u" in trial or "uint32_t)0u" in trial)
    region = widened.split("/* BEGIN-REGIONS */", 1)[-1]
    if "((uint32_t)1u)" not in region and "((uint32_t)0u)" not in region:
        fail("bare 32-bit u constant was not folded to a uint32_t cast")
    if screen.target_width_screen(folded) != "ok":
        fail("folded 32-bit shift failed the 16-bit screen")
    if screen.target_width_screen(_program(_NARROW)) != "ub":
        fail("16-bit model accepted a narrow shift by 20")
    if screen.target_width_screen(_program(_PARTIAL)) != "ub":
        fail("16-bit model accepted a union byte store")
    if screen.target_width_screen(_program(_WIDE)) != "ok":
        fail("16-bit model rejected a uint32_t shift by 20")


def _run_host(src: str) -> str:
    gcc = os.environ.get("CC", "gcc")
    with tempfile.TemporaryDirectory(prefix="gfuzz-reg-") as tmp:
        folder = Path(tmp)
        prog = folder / "prog.c"
        binary = folder / "prog"
        prog.write_text(src, encoding="utf-8")
        compiled = subprocess.run(
            [gcc, "-std=c11", "-O1", "-o", str(binary), str(prog)],
            capture_output=True,
            text=True,
            check=False,
        )
        if compiled.returncode != 0:
            fail("host gcc rejected the shift probe:\n" + compiled.stderr)
        ran = subprocess.run([str(binary)], capture_output=True, text=True, check=False)
        if ran.returncode != 0:
            fail("host shift probe failed")
        return ran.stdout.strip().lower()


def _ticks_ok(path: Path) -> bool:
    return path.is_file() and os.access(path, os.X_OK)


def resolve_ticks() -> Path | None:
    """Fresh asan ticks before a prebuilt bin/, then PATH.

    FUZZ_TICKS wins when it names an executable. A missing ticks is not an
    error: the caller skips the compile probe.
    """
    env = os.environ.get("FUZZ_TICKS")
    if env and _ticks_ok(Path(env)):
        return Path(env)
    candidates = (
        ROOT / "fuzz" / "foundations" / "build-asan" / "bin" / "z88dk-ticks",
        ROOT / "bin" / "z88dk-ticks",
    )
    for path in candidates:
        if _ticks_ok(path):
            return path
    found = shutil.which("z88dk-ticks")
    if found:
        return Path(found)
    return None


def _run_zcc(src: str, args: str, ticks: Path) -> str:
    bin_dir = os.environ["Z88DK_FUZZ_BIN"]
    env = os.environ.copy()
    env["PATH"] = bin_dir + os.pathsep + str(ROOT / "bin") + os.pathsep + env.get("PATH", "")
    env["ZCCCFG"] = str(ROOT / "lib" / "config")
    env.setdefault("ASAN_OPTIONS", "detect_leaks=0:halt_on_error=1:abort_on_error=1")
    env.setdefault("UBSAN_OPTIONS", "halt_on_error=1:abort_on_error=1:print_stacktrace=1")
    with tempfile.TemporaryDirectory(prefix="gfuzz-zcc-") as tmp:
        folder = Path(tmp)
        prog = folder / "prog.c"
        binary = folder / "prog.bin"
        prog.write_text(src, encoding="utf-8")
        compiled = subprocess.run(
            ["zcc", "+test", *args.split(), "-o", str(binary), str(prog)],
            capture_output=True,
            text=True,
            check=False,
            env=env,
        )
        if compiled.returncode != 0 or not binary.is_file():
            fail(f"zcc {args} rejected the shift probe:\n{compiled.stderr}")
        cpu = "-mz80"
        if "8080" in args:
            cpu = "-m8080"
        elif "8085" in args:
            cpu = "-m8085"
        ran = subprocess.run(
            [str(ticks), cpu, "-counter", "100000000", str(binary)],
            capture_output=True,
            text=True,
            check=False,
            env=env,
        )
        for line in ran.stdout.splitlines():
            token = line.strip().lower()
            if len(token) == 8 and all(ch in "0123456789abcdef" for ch in token):
                return token
        fail(f"ticks produced no checksum for {args}: {ran.stdout!r} {ran.stderr!r}")
    return ""


def check_group() -> None:
    src = _program(
        "state = ((state < ((uint32_t)0xffffffffu)) ? ((uint32_t)1u) : ((uint32_t)0u));\n"
    )
    rows = [
        ("sccz80-default", "00000001"),
        ("sccz80-speed", "00000001"),
        ("sccz80-size", "00000001"),
        ("80cc-default", "00000001"),
        ("80cc-speed", "00000001"),
        ("sccz80-8080", "00000000"),
        ("sccz80-8085", "00000000"),
        ("80cc-8080", "00000001"),
        ("80cc-8085", "00000001"),
    ]
    key = cause.group_key(src, rows, "00000001")
    if key != "sccz80-8080,sccz80-8085|value|hibit-rel":
        fail(f"group key {key}")
    other = _program("state = (state ^ ((uint32_t)1u));\n")
    rows2 = [
        ("sccz80-default", "0000000a"),
        ("80cc-default", "0000000b"),
    ]
    key2 = cause.group_key(other, rows2, "0000000a")
    if key2 == key:
        fail("different failures collapsed to one group")
    shifted = _program("state = (state >> 4u);\n")
    shift_feats = cause.features_of(shifted)
    if "rel" in shift_feats or cause.primary_of(shift_feats) != "shift":
        fail(f"shift counted as a comparison: {shift_feats}")
    compared = _program("state = ((state < ((uint32_t)1u)) ? state : tmp);\n")
    if "rel" not in cause.features_of(compared):
        fail("comparison was not classified as rel")


def check_compile_probe() -> None:
    if not os.environ.get("Z88DK_FUZZ_BIN"):
        print("compile probe skipped: Z88DK_FUZZ_BIN is unset")
        return
    ticks = resolve_ticks()
    if ticks is None:
        print(
            "compile probe skipped: z88dk-ticks not found "
            "(FUZZ_TICKS, fuzz/foundations/build-asan/bin/z88dk-ticks, "
            "bin/z88dk-ticks, PATH)"
        )
        return
    src = (
        "#include <stdint.h>\n"
        "#include <stdio.h>\n"
        "int main(void) {\n"
        "    uint32_t s;\n"
        "    s = (((uint32_t)0x00000001u) << 20);\n"
        "    printf(\"%08lx\\n\", (unsigned long)s);\n"
        "    return 0;\n"
        "}\n"
    )
    host = _run_host(src)
    if host != "00100000":
        fail(f"host shift probe printed {host}")
    for args in (
        "-compiler=sccz80 -vn",
        "-compiler=80cc -vn",
        "-compiler=sccz80 -vn -clib=8080",
        "-compiler=80cc -vn -clib=8085",
    ):
        got = _run_zcc(src, args, ticks)
        if got != "00100000":
            fail(f"{args} printed {got}, host printed 00100000")
    print("compile probe ok")


def main() -> int:
    check_generator()
    check_fold()
    check_group()
    check_compile_probe()
    print("regress ok")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
