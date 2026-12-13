#!/usr/bin/env python3
"""Fast BENCH_MATRIX.txt refresh: re-measure ONLY the 80cc-fp/80cc-sp
columns, reusing sccz80/xcc/sdcc from the last committed snapshot untouched.

Use this after an 80cc-only codegen change (the common case this session --
sccz80/xcc/sdcc are separate toolchains this repo does not touch day to day,
so re-running them on every refresh is wasted time). Run
gen_bench_matrix3.py itself instead when those reference compilers, or the
BENCHES/CPUS list, might actually have moved.

Usage: refresh_80cc_matrix.py BENCH_MATRIX.txt [bench ...] > new.txt
       Prints the whole file with only the 80cc-fp / 80cc-sp cells re-measured;
       every other column (sccz80, xcc, x80cc, llvmz80, sdcc), the notes and the
       layout are carried over.
"""
import sys, re
sys.path.insert(0, __import__('os').path.dirname(__import__('os').path.realpath(__file__)))
import gen_bench_matrix3 as gm


def main():
    """Re-measure the 80cc-fp and 80cc-sp cells of the matrix in argv[1] and print
    the whole file: every other column, the notes and the layout are kept. Extra
    arguments limit the refresh to those benchmarks."""
    if len(sys.argv) < 2:
        print(__doc__, file=sys.stderr)
        sys.exit(1)
    path, only = sys.argv[1], sys.argv[2:]
    text = open(path, encoding="utf-8").read().split("\n")
    first = next(i for i, l in enumerate(text) if l.startswith("┌"))
    last = max(i for i, l in enumerate(text) if l.startswith("└"))
    rows = [[c.strip() for c in l.strip("│").split("│")]
            for l in text[first:last + 1] if l.startswith("│")]
    hdr, data = rows[0], rows[1:]
    ifp, isp = hdr.index("80cc-fp"), hdr.index("80cc-sp")
    cfg = {cpu: (cflag, mach) for cpu, _t, cflag, mach in gm.CPUS}
    # gm.cell builds to one file per bench and frame mode, so a bench's cells
    # run one after another; different benches run in parallel (MX_JOBS).
    by_bench = {}
    for r in data:
        if (only and r[0] not in only) or r[1] not in cfg:
            continue
        by_bench.setdefault(r[0], []).append(r)

    def do_bench(rs):
        for r in rs:
            cflag, mach = cfg[r[1]]
            r[isp] = gm.cell(r[0], cflag, mach, "80cc", False)
            r[ifp] = ("= sp (no IX)" if r[1] in gm.NO_IX
                      else gm.cell(r[0], cflag, mach, "80cc", True))
            print(f"  {r[0]:<13} {r[1]:<6} {r[ifp]:<20} {r[isp]}", file=sys.stderr, flush=True)

    from concurrent.futures import ThreadPoolExecutor
    with ThreadPoolExecutor(int(__import__('os').environ.get("MX_JOBS", "6"))) as ex:
        list(ex.map(do_bench, by_bench.values()))
    rows = [hdr] + data
    n = len(hdr)
    w = [max(len(r[i]) for r in rows) for i in range(n)]
    def line(l, m, rr): return l + m.join("─" * (x + 2) for x in w) + rr
    def row(c): return "│ " + " │ ".join(c[i].ljust(w[i]) for i in range(n)) + " │"
    out = text[:first] + [line("┌", "┬", "┐"), row(hdr), line("├", "┼", "┤")]
    for i, r in enumerate(data):
        out.append(row(r))
        out.append(line("├", "┼", "┤") if i != len(data) - 1 else line("└", "┴", "┘"))
    print("\n".join(out + text[last + 1:]), end="")


if __name__ == "__main__":
    main()
