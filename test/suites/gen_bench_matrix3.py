#!/usr/bin/env python3
"""Build a complete, fresh benchmark matrix — every bench (including the seven
M4 FORTH benchmark rows) x every CPU x 80cc-fp / 80cc-sp, with sccz80 and sdcc
as z80-only reference columns.

It measures every benchmark in BENCHES and does not reuse a table skeleton.
Each cell is `bytes / ticks(millions)`; a bench that will not build or run
on a CPU is recorded rather than skipped, so gaps stay visible.

Output goes to stdout as the box-drawn table for BENCH_MATRIX.txt.

    gen_bench_matrix3.py --add-x80cc|--add-llvmz80 BENCH_MATRIX.txt [bench ...]
adds, or refreshes, the x80cc (z80 and 8080) or llvmz80 (z80) column of an
existing matrix, and leaves the other columns alone.
    gen_bench_matrix3.py --refresh-sccz80 BENCH_MATRIX.txt [bench ...]
replaces the sccz80 column with a sccz80+inline column measured with
--opt-code-speed=inlineints, leaving the other columns alone.
"""
import os, re, subprocess, sys

# MX_SUITES names another test/suites (an old checkout, for a backfill): its
# benchmark sources and framework are measured instead of this tree's.
SUITES = os.environ.get("MX_SUITES") or os.path.dirname(os.path.realpath(__file__))
ROOT   = os.path.abspath(os.path.join(SUITES, "../.."))
# MX_ROOT names the tree whose bin/ and lib/ to run (default: this one), for a
# machine where the tools of this tree are not the ones that run.
TOOLS  = os.environ.get("MX_ROOT", ROOT)
ENV    = dict(os.environ, ZCCCFG=os.path.join(TOOLS, "lib/config"),
              PATH=os.path.join(TOOLS, "bin") + ":" + os.environ["PATH"])

BENCHES = ("charbench crcbench intbench ptrbench sieve rle sortbench queenbench "
           "searchbench switchbench structbench vecbench recordbench maskbench "
           "strbench listbench interpbench matrixbench hashbench fixedbench "
           "histbench lexbench bitfieldbench widthbench predbench cmpbench shiftbench lshiftbench "
           "localbench divbench callbench md5 charmulbench m4gcd m4bitcount "
           "m4josephus m4kadane m4doors m4memory m4vcfe m4pangram").split()

# cpu -> (make target, zcc clib flag, ticks machine flag)
CPUS = [
    ("z80",   "test.bin",          "",              ""),
    ("z80n",  "test_z80n.bin",     "-clib=z80n",    "-mz80n"),
    ("z180",  "test_z180.bin",     "-clib=z180",    "-mz180"),
    ("ez80",  "test_ez80_z80.bin", "-clib=ez80_z80","-mez80_z80"),
    ("r2ka",  "test_r2ka.bin",     "-clib=rabbit",  "-mr2ka"),
    ("r4k",   "test_r4k.bin",      "-clib=rabbit4k","-mr4k"),
    ("r6k",   "test_r6k.bin",      "-clib=rabbit6k","-mr6k"),
    ("kc160", "test_kc160.bin",    "-clib=kc160",   "-mkc160"),
    # No separate clib (see src/80cc/R800_TARGET_PLAN.md): the object stays
    # z80-stamped and links the plain z80/test clib unmodified.
    ("r800",  "test.bin",          "-mr800",        "-mr800"),
    ("8080",  "test_8080.bin",     "-clib=8080",    "-m8080"),
    ("8085",  "test_8085.bin",     "-clib=8085",    "-m8085"),
    ("gbz80", "test_gbz80.bin",    "-clib=gbz80",   "-mgbz80"),
    ("vm1",   "test_vm1.bin",      "-clib=vm1",     "-mvm1"),
]
# no index registers, so -fframe-pointer is a no-op and fp == sp. vm1 is an
# 8080-class core (its index home is the RS-prefixed h'l', not IX/IY).
NO_IX = {"gbz80", "8080", "8085", "vm1"}

# sdcc only has ports for these. r2ka needs the sdcc_opt.1 section rules
# (_XABS/_IIVT/.equ) plus the ioi/ioe prefix rule to get through z80asm;
# without them every Rabbit cell is a BUILD. r4k/r6k are not sdcc ports at all.
SDCC_CPUS = {"z80", "z80n", "z180", "ez80", "r2ka", "gbz80", "r800"}

TMP = os.environ.get("MX_TMP", "/tmp/80cc_mx")
os.makedirs(TMP, exist_ok=True)


def sh(cmd, cwd=SUITES, timeout=400):
    try:
        return subprocess.run(cmd, cwd=cwd, env=ENV, shell=True,
                              capture_output=True, text=True, timeout=timeout)
    except subprocess.TimeoutExpired:
        return None


def fmt(r):
    """Format a measure() result as 'NNNNB / N.NNM', or a marker."""
    status, size, ticks = r
    if status == "BUILD":
        return "BUILD"
    if status == "HANG":
        return f"{size}B / HANG"
    if status == "RUN":
        return f"{size}B / RUN"
    if status == "WRONG":
        return f"{size}B / WRONG"
    return f"{size}B / {ticks/1e6:.2f}M"


def cell(bench, cpu_flag, mach, compiler, fp, extra=""):
    """Build and run one cell; return 'NNNNB / N.NNM', or a marker."""
    return fmt(measure(bench, cpu_flag, mach, compiler, fp, extra))


def measure(bench, cpu_flag, mach, compiler, fp, extra=""):
    """Build and run one cell; return (status, bytes, ticks). status is OK, BUILD,
    RUN (no tick count), WRONG (a failed assertion) or HANG; ticks is exact."""
    # most benches are <dir>/<dir>.c but not all (rle/rle_encode.c) — glob
    import glob as _g
    cands = sorted(_g.glob(os.path.join(SUITES, bench, "*.c")))
    src = next((c for c in cands if os.path.basename(c) == bench + ".c"), None) or cands[0]
    tag = "_inline" if "inlineints" in extra else ""
    out = os.path.join(TMP, f"{bench}_{compiler}_{'fp' if fp else 'sp'}{tag}.bin")
    if compiler != "80cc":
        fpflag = ""
    elif fp:
        fpflag = os.environ.get("MX_FPFLAG", "-Cc-fframe-pointer")
    else:
        fpflag = "-Cc-fomit-frame-pointer"
    # the llvmz80 clang calls through function pointers via __call_iy, which the
    # classic library does not provide yet: a harness-only `jp (iy)` shim
    extra_shim = f"{SUITES}/llvmz80_call_iy.asm" if compiler == "llvmz80" else ""
    cmd = (f"zcc +test -vn {cpu_flag} -compiler={compiler} {fpflag} {extra} "
           f"-DNO_LOG_RUNNING -DNO_LOG_PASSED -I{SUITES}/../framework "
           f"-I{SUITES}/{bench} {SUITES}/../framework/test.c {src} {extra_shim} "
           f"-o {out} -create-app")
    r = sh(cmd)
    if r is None or r.returncode != 0 or not os.path.exists(out):
        return ("BUILD", None, None)
    size = os.path.getsize(out)
    # Run FROM THE BENCH DIRECTORY. md5sum.c does MDFile("md5test.bin"), an
    # open() relative to the CWD, so a run from test/suites mismatches the digest
    # and reports a false `WRONG` on every md5 cell.
    r = sh(f"z88dk-ticks -w 300 {mach} {out}", cwd=os.path.join(SUITES, bench))
    if r is None:
        return ("HANG", size, None)
    m = re.search(r"Ticks:\s*(\d+)", r.stdout + r.stderr)
    if not m:
        return ("RUN", size, None)
    # the framework always prints "N run, N passed, M failed" — read M, do not
    # just look for the word
    fail = re.search(r"(\d+)\s+failed", r.stdout + r.stderr)
    if fail and int(fail.group(1)) > 0:
        return ("WRONG", size, None)
    return ("OK", size, int(m.group(1)))


def xcc_measure(bench, profile):
    """xcc is a separate toolchain outside the zcc bench harness and is z80-only.
    Its own failures (BUILD/HANG/WRONG) are its results, not ours."""
    import glob as _g
    d = os.path.join(SUITES, bench)
    srcs = sorted(os.path.basename(f) for f in _g.glob(os.path.join(d, "*.c")))
    if not srcs:
        return None
    out = os.path.join(TMP, f"{bench}_xcc{profile}.bin")
    if os.path.exists(out):
        os.remove(out)
    r = sh(f"zcc +test -vn -Cx{profile} -compiler=xcc -I../../framework "
           f"-DNO_LOG_RUNNING -DNO_LOG_PASSED ../../framework/test.c "
           f"{' '.join(srcs)} -o {out} -create-app", cwd=d)
    if r is None or not os.path.exists(out):
        return ("BUILD", None, None)
    size = os.path.getsize(out)
    r = sh(f"z88dk-ticks -w 300 {out}", cwd=d)
    if r is None:
        return ("HANG", size, None)
    m = re.search(r"Ticks:\s*(\d+)", r.stdout + r.stderr)
    if not m:
        return ("RUN", size, None)
    fail = re.search(r"(\d+)\s+failed", r.stdout + r.stderr)
    if fail and int(fail.group(1)) > 0:
        return ("WRONG", size, None)
    return ("OK", size, int(m.group(1)))


def xcc_cell(bench, profile):
    r = xcc_measure(bench, profile)
    return "—" if r is None else fmt(r)


def main():
    only = sys.argv[1:]
    benches = [b for b in BENCHES if not only or b in only]
    rows = []
    for b in benches:
        for cpu, _tgt, cflag, mach in CPUS:
            sccz80 = cell(b, cflag, mach, "sccz80", False)
            xos    = xcc_cell(b, "-Os") if cpu == "z80" else "—"
            xof    = xcc_cell(b, "-Of") if cpu == "z80" else "—"
            sdcc   = cell(b, cflag, mach, "sdcc",   False) if cpu in SDCC_CPUS else "—"
            sp     = cell(b, cflag, mach, "80cc", False)
            fp     = "= sp (no IX)" if cpu in NO_IX else cell(b, cflag, mach, "80cc", True)
            rows.append((b, cpu, sccz80, xos, xof, sdcc, fp, sp))
            print(f"  {b:<13} {cpu:<6} {fp:<20} {sp}", file=sys.stderr, flush=True)

    hdr = ("benchmark", "cpu", "sccz80", "xcc -Os", "xcc -Of", "sdcc",
           "80cc-fp", "80cc-sp")
    w = [max(len(str(r[i])) for r in rows + [hdr]) for i in range(8)]
    def line(l, m, rr): return l + m.join("─" * (x + 2) for x in w) + rr
    def row(c):  return "│ " + " │ ".join(str(c[i]).ljust(w[i]) for i in range(8)) + " │"
    print(line("┌", "┬", "┐"))
    print(row(hdr))
    print(line("├", "┼", "┤"))
    for i, r in enumerate(rows):
        print(row(r))
        if i != len(rows) - 1:
            print(line("├", "┼", "┤"))
    print(line("└", "┴", "┘"))


# column -> (compiler, the CPUs it is measured for, the column it goes after or
# before). A column goes where it will not be taken for one of the 80cc ones.
COLUMNS = {
    "x80cc":   ("x80cc",   ("z80", "8080"), "after",  "xcc -Of"),
    "llvmz80": ("llvmz80", ("z80",),        "before", "sdcc"),
}


def add_column(path, name, only):
    """Add the column `name` to the matrix in `path` and print the result.

    It is measured for the CPUs COLUMNS gives and the other rows get a dash;
    every other column is carried over as it is. A column that is already there is
    moved to its place and kept for the benchmarks not named in `only`."""
    compiler, cpus, how, anchor = COLUMNS[name]
    text = open(path, encoding="utf-8").read().split("\n")
    first = next(i for i, l in enumerate(text) if l.startswith("┌"))
    last = max(i for i, l in enumerate(text) if l.startswith("└"))
    rows = [[c.strip() for c in l.strip("│").split("│")]
            for l in text[first:last + 1] if l.startswith("│")]
    hdr, data = rows[0], rows[1:]
    if name in hdr:
        old = hdr.index(name)
        hdr.pop(old)
        vals = [r.pop(old) for r in data]
    else:
        vals = ["—"] * len(data)
    want = hdr.index(anchor) + (1 if how == "after" else 0)
    hdr.insert(want, name)
    for r, v in zip(data, vals):
        r.insert(want, v)
    cfg = {cpu: (cflag, mach) for cpu, _t, cflag, mach in CPUS}
    for r in data:
        if r[1] in cpus and (not only or r[0] in only):
            r[want] = cell(r[0], cfg[r[1]][0], cfg[r[1]][1], compiler, False)
            print(f"  {r[0]:<13} {r[1]:<6} {r[want]}", file=sys.stderr, flush=True)
    rows = [hdr] + data
    n = len(hdr)
    w = [max(len(r[i]) for r in rows) for i in range(n)]
    def line(l, m, rr): return l + m.join("─" * (x + 2) for x in w) + rr
    def row(c):  return "│ " + " │ ".join(c[i].ljust(w[i]) for i in range(n)) + " │"
    out = text[:first] + [line("┌", "┬", "┐"), row(hdr), line("├", "┼", "┤")]
    for i, r in enumerate(data):
        out.append(row(r))
        out.append(line("├", "┼", "┤") if i != len(data) - 1 else line("└", "┴", "┘"))
    print("\n".join(out + text[last + 1:]), end="")


def refresh_sccz80(path, only):
    """Replace the sccz80 column in `path` with a sccz80+inline column.

    The column is built with --opt-code-speed=inlineints, the switch that
    loads lib/sccz80_inline_common. The old non-inline sccz80 column is
    removed. Every other column is carried over unchanged. Rows not named
    in `only` keep their old values."""
    text = open(path, encoding="utf-8").read().split("\n")
    first = next(i for i, l in enumerate(text) if l.startswith("┌"))
    last = max(i for i, l in enumerate(text) if l.startswith("└"))
    rows = [[c.strip() for c in l.strip("│").split("│")]
            for l in text[first:last + 1] if l.startswith("│")]
    hdr, data = rows[0], rows[1:]
    if "sccz80" in hdr:
        si = hdr.index("sccz80")
        hdr.pop(si)
        for r in data:
            r.pop(si)
    else:
        si = hdr.index("sccz80+inline") if "sccz80+inline" in hdr else 1
    name = "sccz80+inline"
    if name in hdr:
        ii = hdr.index(name)
    else:
        ii = si
        hdr.insert(ii, name)
        for r in data:
            r.insert(ii, "—")
    cfg = {cpu: (cflag, mach) for cpu, _t, cflag, mach in CPUS}
    for r in data:
        if r[1] in cfg and (not only or r[0] in only):
            cflag, mach = cfg[r[1]]
            r[ii] = cell(r[0], cflag, mach, "sccz80", False,
                         "--opt-code-speed=inlineints")
            print(f"  {r[0]:<13} {r[1]:<6} {r[ii]}",
                  file=sys.stderr, flush=True)
    rows = [hdr] + data
    n = len(hdr)
    w = [max(len(r[i]) for r in rows) for i in range(n)]
    def line(l, m, rr): return l + m.join("─" * (x + 2) for x in w) + rr
    def row(c):  return "│ " + " │ ".join(c[i].ljust(w[i]) for i in range(n)) + " │"
    out = text[:first] + [line("┌", "┬", "┐"), row(hdr), line("├", "┼", "┤")]
    for i, r in enumerate(data):
        out.append(row(r))
        out.append(line("├", "┼", "┤") if i != len(data) - 1 else line("└", "┴", "┘"))
    print("\n".join(out + text[last + 1:]), end="")


if __name__ == "__main__":
    if len(sys.argv) > 2 and sys.argv[1] in ("--add-x80cc", "--add-llvmz80"):
        add_column(sys.argv[2], sys.argv[1][6:], sys.argv[3:])
    elif len(sys.argv) > 2 and sys.argv[1] == "--refresh-sccz80":
        refresh_sccz80(sys.argv[2], sys.argv[3:])
    else:
        main()
