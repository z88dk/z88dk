#!/usr/bin/env python3
"""Continual benchmark history: BENCH_HISTORY.jsonl, one JSON object per line.

    bench_history.py run [--note TEXT] [--columns a,b] [--benches x y] [--cpus z80 8080]
        measure the matrix (all of it by default) and append one "run" record
    bench_history.py event TEXT [--date ISO] [--tag T ...] [--compiler C ...]
        append an "event": a change to the environment that the tools cannot see
        (a compiler updated, a library rebuilt, a benchmark edited, a rule changed)
    bench_history.py import-legacy
        rebuild the records for the BENCH_MATRIX.txt snapshots in git history
    bench_history.py check
        validate the file and print what it holds

The history can also live as one file per record (the bench repo does this, so two
runs never conflict): run/event --out DIR write DIR/runs/<id>.json or
DIR/events/<id>.json instead of appending, export DIR splits BENCH_HISTORY.jsonl
into that layout, and join DIR prints the records of that layout as JSONL, in date
order.

Records ("v": 1). The file only grows; a consumer replays it in order.

  run    id, date, source ("measured" | "legacy-git"), note, git{sha,branch,dirty},
         env{host, tools{name:{version,sha}}, rules{file:sha}}, bench_rev{bench:tree},
         ticks_exact, columns[], cells[[bench, cpu, column, bytes, ticks, status(, compile_s)]]
  event  id, date, text, tags[], compilers[], optional cpus[] (the CPUs whose cells it can
         change) and commit. Tag "measurement" marks a change to z88dk-ticks or the
         harness: a cell that moves after one is not a compiler change on those CPUs.

status is OK, BUILD, RUN, WRONG or HANG. ticks is the exact count from z88dk-ticks
for a measured run; a legacy cell has only millions to two places (ticks_exact is
false, ticks is that value x 1e6). A run lists in "columns" only the columns it
measured: the state at any date is the latest cell per (bench, cpu, column) from
the runs before it. "bench_rev" is the git tree of each benchmark directory, so a
change of workload shows as a change of rev: ticks do not compare across it.
"""
import argparse, datetime, hashlib, json, os, platform, re, subprocess, sys

HERE = os.path.dirname(os.path.realpath(__file__))
sys.path.insert(0, HERE)
import gen_bench_matrix3 as gm

HISTORY = os.environ.get("BENCH_HISTORY", os.path.join(HERE, "BENCH_HISTORY.jsonl"))
REPO = gm.ROOT
SCHEMA = 1

# column -> (compiler label for the record, CPUs, how to measure)
INLINE = "--opt-code-speed=inlineints"
COLUMNS = ["sccz80+inline", "xcc -Os", "xcc -Of", "x80cc", "llvmz80", "sdcc",
           "80cc-fp", "80cc-sp"]


# zcc maps x80cc to z80 or 8080 code; it has no rabbit or gbz80 support
X80CC_CPUS = ("z80", "z80n", "z180", "ez80", "kc160", "r800", "8080", "8085", "vm1")

def cpus_for(col):
    if col in ("xcc -Os", "xcc -Of", "llvmz80"):
        return ["z80"]
    if col == "x80cc":   # the CPUs zcc accepts it for
        return [c for c, *_ in gm.CPUS if c in X80CC_CPUS]
    if col == "sdcc":
        return [c for c, *_ in gm.CPUS if c in gm.SDCC_CPUS]
    if col == "80cc-fp":
        return [c for c, *_ in gm.CPUS if c not in gm.NO_IX]
    return [c for c, *_ in gm.CPUS]


def measure(col, bench, cpu):
    cfg = {c: (f, m) for c, _t, f, m in gm.CPUS}[cpu]
    if col == "xcc -Os":
        return gm.xcc_measure(bench, "-Os")
    if col == "xcc -Of":
        return gm.xcc_measure(bench, "-Of")
    if col == "sccz80+inline":
        return gm.measure(bench, *cfg, "sccz80", False, INLINE)
    if col in ("80cc-fp", "80cc-sp"):
        return gm.measure(bench, *cfg, "80cc", col == "80cc-fp")
    return gm.measure(bench, *cfg, col, False)   # x80cc, llvmz80, sdcc


# ---- environment ----------------------------------------------------------

def run(cmd, cwd=REPO):
    try:
        r = subprocess.run(cmd, cwd=cwd, env=gm.ENV, shell=True, capture_output=True,
                           text=True, timeout=60)
        return (r.stdout + r.stderr).strip()
    except Exception as e:
        return f"error: {e}"


def sha_file(path, n=12):
    try:
        with open(path, "rb") as f:
            return hashlib.sha256(f.read()).hexdigest()[:n]
    except OSError:
        return None


def first_line(text, pat=None):
    for l in text.splitlines():
        if l.strip() and (pat is None or re.search(pat, l)):
            return l.strip()
    return ""


def environment():
    b = os.path.join(gm.TOOLS, "bin")
    tools = {
        "zcc":        ("zcc", None),
        "80cc":       ("z88dk-80cc", None),
        "sccz80":     ("z88dk-sccz80", "-v"),
        "z80asm":     ("z88dk-z80asm", "-h"),
        "zsdcc":      ("z88dk-zsdcc", "--version"),
        "ticks":      ("z88dk-ticks", None),
        "xcc":        ("xcc", "--version"),
        "x80cc":      ("x80cc", "--version"),
        "llvmz80":    ("llvmz80-clang", "--version"),
    }
    out = {}
    for name, (exe, flag) in tools.items():
        p = os.path.join(b, exe)
        if not os.path.exists(p):
            out[name] = {"version": None, "sha": None}
            continue
        ver = run(f"'{p}' {flag or ''} 2>&1 | head -3")
        if name == "zsdcc":
            ver = first_line(ver, r"#\d+") or first_line(run(f"'{p}' --version 2>&1 | grep -i 'sdcc' | head -3"))
        elif name in ("zcc", "80cc", "ticks"):
            ver = first_line(ver, r"[Vv]ersion|v\d|\d{5}")
        else:
            ver = first_line(ver)
        out[name] = {"version": ver, "sha": sha_file(p)}
    libs = {n: sha_file(os.path.join(gm.TOOLS, "lib/clibs", n)) for n in
            ("z80_clib.lib", "z80_crt0.lib", "z80_opt.lib", "test_clib.lib") }
    rules = {}
    lib = os.path.join(gm.TOOLS, "lib")
    for f in sorted(os.listdir(lib)):
        if re.match(r"(80cc_rules|x80cc_rules|xcc_rules|clang_rules|sccz80_rules|sccz80_inline)", f) and not f.endswith((".swp", ".save")):
            rules[f] = sha_file(os.path.join(lib, f))
    host = {"os": platform.platform(), "machine": platform.machine(),
            "cpu": run("sysctl -n machdep.cpu.brand_string 2>/dev/null") or platform.processor(),
            "python": platform.python_version()}
    env = {"host": host, "tools": out, "libs": libs, "rules": rules}
    if image():
        env["image"] = image()
    return env


def git_info():
    """The commit the tools were built from. A docker image has no .git; it carries
    the short sha in git_rev (and the commit count in git_count) instead."""
    sha = run("git rev-parse --short=10 HEAD 2>/dev/null")
    if not re.fullmatch(r"[0-9a-f]{7,40}", sha):
        sha = os.environ.get("git_rev", "") or os.environ.get("BENCH_GIT_SHA", "")
        if not sha:      # zcc's version is <commit count>-<sha>-<date>
            m = re.search(r"-([0-9a-f]{7,10})-\d{8}", run(os.path.join(gm.TOOLS, "bin", "zcc") + " 2>&1 | head -5"))
            sha = m.group(1) if m else ""
        return {"sha": sha, "branch": "", "dirty": [], "count": os.environ.get("git_count", "")}
    dirty = run("git status --porcelain -uno | awk '{print $2}'").splitlines()
    return {"sha": sha, "branch": run("git rev-parse --abbrev-ref HEAD"),
            "dirty": [d for d in dirty if d.startswith(("src/80cc", "lib/", "libsrc/", "test/suites", "include/"))]}


SRC_EXT = (".c", ".h", ".s", ".asm", ".inc", ".m4")


def bench_revs(benches):
    """sha1 of each benchmark's source files (names and bytes). No git needed, so it
    is the same in a checkout and in a docker image. A new value means the workload
    changed: ticks before and after do not compare."""
    revs = {}
    for b in benches:
        d = os.path.join(gm.SUITES, b)
        h = hashlib.sha1()
        n = 0
        for f in sorted(os.listdir(d)) if os.path.isdir(d) else []:
            if f.endswith(SRC_EXT) and os.path.isfile(os.path.join(d, f)):
                h.update(f.encode() + b"\0" + open(os.path.join(d, f), "rb").read() + b"\0")
                n += 1
        revs[b] = h.hexdigest()[:10] if n else None
    return revs


def image():
    """The docker image the run used, when BENCH_IMAGE says so (name@sha256:...)."""
    return os.environ.get("BENCH_IMAGE", "")


# ---- file ------------------------------------------------------------------

def append(rec, out=None):
    rec = dict(rec, v=SCHEMA)
    if out:
        write_record(out, rec)
        return
    with open(HISTORY, "a", encoding="utf-8") as f:
        f.write(json.dumps(rec, separators=(",", ":"), ensure_ascii=False) + "\n")


def write_record(out, rec):
    """One file per record: out/runs/<id>.json or out/events/<id>.json."""
    sub = "runs" if rec["type"] == "run" else "events"
    os.makedirs(os.path.join(out, sub), exist_ok=True)
    name = re.sub(r"[^0-9A-Za-z.+-]", "-", rec["id"]) + ".json"
    path = os.path.join(out, sub, name)
    if os.path.exists(path):
        raise SystemExit(f"{path} exists: a record is never rewritten")
    with open(path, "w", encoding="utf-8") as f:
        f.write(json.dumps(rec, separators=(",", ":"), ensure_ascii=False) + "\n")


def load_dir(d):
    recs = []
    for sub in ("runs", "events"):
        p = os.path.join(d, sub)
        for n in sorted(os.listdir(p)) if os.path.isdir(p) else []:
            if n.endswith(".json"):
                recs.append(json.load(open(os.path.join(p, n), encoding="utf-8")))
    return sorted(recs, key=lambda r: (r["date"], r["type"], r["id"]))


def load():
    out = []
    if os.path.exists(HISTORY):
        for n, l in enumerate(open(HISTORY, encoding="utf-8"), 1):
            if l.strip():
                try:
                    out.append(json.loads(l))
                except ValueError as e:
                    raise SystemExit(f"{HISTORY}:{n}: {e}")
    return out


def now():
    return datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")


# ---- commands --------------------------------------------------------------

def cmd_run(a):
    from concurrent.futures import ThreadPoolExecutor
    cols = a.columns.split(",") if a.columns else COLUMNS
    for c in cols:
        if c not in COLUMNS:
            raise SystemExit(f"unknown column {c!r}; known: {', '.join(COLUMNS)}")
    benches = a.benches or gm.BENCHES
    started = now()
    env, git = environment(), git_info()
    revs = bench_revs(benches)
    jobs = {}
    for b in benches:
        for c in cols:
            for cpu in cpus_for(c):
                if a.cpus and cpu not in a.cpus:
                    continue
                jobs.setdefault(b, []).append((c, cpu))

    def do(b):
        res = []
        for c, cpu in jobs[b]:
            r = measure(c, b, cpu)
            if r is None:
                continue
            status, size, ticks = r
            res.append([b, cpu, c, size, ticks, status])
            print(f"  {b:<13} {cpu:<6} {c:<14} {status} {size} {ticks}", file=sys.stderr, flush=True)
        return res

    with ThreadPoolExecutor(int(os.environ.get("MX_JOBS", "6"))) as ex:
        cells = [c for part in ex.map(do, jobs) for c in part]
    append(out=a.out, rec={"type": "run", "id": started, "date": started, "source": "measured",
            "note": a.note or "", "git": git, "env": env, "bench_rev": revs,
            "ticks_exact": True, "columns": cols, "cells": cells})
    bad = sum(1 for c in cells if c[5] != "OK")
    print(f"appended run {started}: {len(cells)} cells, {bad} not OK", file=sys.stderr)


def cmd_event(a):
    date = a.date or now()
    rec = {"type": "event", "id": date, "date": date, "text": a.text,
           "tags": a.tag or [], "compilers": a.compiler or []}
    if a.cpus:
        rec["cpus"] = a.cpus
    if a.commit:
        rec["commit"] = a.commit
    append(out=a.out, rec=rec)
    print("appended event", date, file=sys.stderr)


# The columns that are a compiler. Old matrix files also held small side tables (a CPU
# comparison, before/after pairs) whose headers are not compilers: they are not results.
KNOWN_COLUMNS = {"sccz80", "sccz80+inline", "sdcc", "sdcc-max", "xcc -Os", "xcc -Of",
                 "x80cc", "llvmz80", "80cc-fp", "80cc-sp"}

CELL = re.compile(r"^(\d[\d,]*)\s*B\s*(?:/\s*(?:([\d.]+)\s*M|(RUN|WRONG|HANG)))?$")


def parse_matrix(text):
    """-> (columns{col:{(bench,cpu):(bytes,ticks,status)}}, versions{}, notes)"""
    cols, rows, hdr = None, {}, None
    for ln in text.splitlines():
        if not ln.startswith("│"):
            continue
        cells = [c.strip() for c in ln.strip("│").split("│")]
        if cells[0] == "benchmark":
            hdr = cells[2:]
            continue
        if hdr is None or len(cells) != len(hdr) + 2:
            continue
        for c, v in zip(hdr, cells[2:]):
            if c not in KNOWN_COLUMNS:
                continue
            m = CELL.match(v)
            if m:
                size = int(m.group(1).replace(",", ""))
                if m.group(2):
                    val = (size, round(float(m.group(2)) * 1e6), "OK")
                else:
                    val = (size, None, m.group(3) or "RUN")
            elif v in ("BUILD", "RUN", "WRONG", "HANG"):
                val = (None, None, v)
            else:
                continue
            rows.setdefault(c, {})[(cells[0], cells[1])] = val
    versions, on = {}, False
    for ln in text.splitlines():
        if ln.startswith("Compiler versions"):
            on = True
            continue
        if on:
            if not ln.strip():
                break
            k, _, v = ln.strip().partition("  ")
            versions[k] = v.strip()
    notes = text.split("┌", 1)[0].strip()
    return rows, versions, notes


def full_state(cols):
    return {c: dict(d) for c, d in cols.items()}


def parse_history_txt(path):
    """The older tables kept in BENCH_MATRIX.history.txt: each starts with a line
    'DD/MM/YYYY — note', followed by prose and then a box-drawn table."""
    text = open(path, encoding="utf-8").read()
    starts = [m.start() for m in re.finditer(r"(?m)^\d{2}/\d{2}/\d{4} — ", text)]
    out = []
    for i, st in enumerate(starts):
        chunk = text[st:(starts[i + 1] if i + 1 < len(starts) else len(text))]
        d, mth, y = chunk[:10].split("/")
        cols, versions, notes = parse_matrix(chunk)
        if cols:
            out.append({"date": f"{y}-{mth}-{d}T12:00:00Z", "sha": "", "note": chunk.split("\n", 1)[0],
                        "versions": versions, "notes": notes, "cols": cols, "source": "legacy-history"})
    return out


def parse_md(path):
    """The raw-data tables of a BENCH_MATRIX.md: '## bench' then '| CPU | Config | Bytes |
    Ticks | Compile s | Pass |'. -> {col: {(bench, cpu): (bytes, ticks, status, compile_s)}}"""
    cols, bench = {}, None
    raw = open(path, encoding="utf-8").read()
    raw = raw[raw.index("## Raw data"):]
    for ln in raw.splitlines():
        if ln.startswith("## ") and not ln.startswith("## Raw"):
            bench = ln[3:].strip()
            continue
        c = [x.strip() for x in ln.strip().strip("|").split("|")]
        if c[1:2] == ["80cc-fp"] and c[0] in gm.NO_IX:
            continue                         # no index register: fp is sp, not a result
        if bench and len(c) == 6 and c[2] == "BUILDFAIL":
            cols.setdefault(c[1], {})[(bench, c[0])] = (None, None, "BUILD",
                                                         float(c[4]) if c[4][:1].isdigit() else None)
        elif bench and len(c) == 6 and c[2][:1].isdigit():
            size = int(c[2].replace(",", ""))
            ticks = int(c[3].replace(",", "")) if c[3][:1].isdigit() else None
            if c[5].lower().startswith("pass") and ticks:
                st = "OK"
            elif ticks is None:
                st = "RUN"                   # built, but no tick count
            else:
                st = "WRONG"                 # ran and failed its assertions
                ticks = None
            cols.setdefault(c[1], {})[(bench, c[0])] = (
                size, ticks, st, float(c[4]) if c[4][:1].isdigit() else None)
    return cols


def cmd_import_legacy(a):
    """Rebuild every imported record, in date order, from: the git history of
    BENCH_MATRIX.txt; the older tables in BENCH_MATRIX.history.txt that no git snapshot
    matches; and (--md FILE DATE BRANCH) a BENCH_MATRIX.md. Measured runs are kept."""
    path = "test/suites/BENCH_MATRIX.txt"
    snaps = []
    for line in run(f"git log --reverse --format='%H%x09%h%x09%aI%x09%s' -- {path}").splitlines():
        H, h, d, subj = line.split("\t", 3)
        try:
            text = subprocess.check_output(["git", "-C", REPO, "show", f"{H}:{path}"],
                                           text=True, errors="replace")
        except subprocess.CalledProcessError:
            continue
        cols, versions, notes = parse_matrix(text)
        if cols:
            body = run(f"git log -1 --format=%b {H}")
            snaps.append({"date": d, "sha": h, "note": subj + (("\n\n" + body) if body else ""),
                          "versions": versions, "notes": notes, "cols": cols, "source": "legacy-git"})
    git_states = [full_state(s["cols"]) for s in snaps]
    hist = os.path.join(HERE, "BENCH_MATRIX.history.txt")
    if os.path.exists(hist):
        for h in parse_history_txt(hist):
            if full_state(h["cols"]) in git_states:
                continue
            snaps.append(h)
    if a.md:
        md, date, branch = a.md
        cols = {c: {k: v[:3] for k, v in d.items()} for c, d in parse_md(md).items()}
        ct = {(c, k[0], k[1]): v[3] for c, d in parse_md(md).items() for k, v in d.items()}
        sha = run(f"git rev-list -1 --before={date}T23:59:59 {branch} 2>/dev/null")[:10]
        snaps.append({"date": f"{date}T12:00:00Z", "sha": sha, "note": f"BENCH_MATRIX.md of {date} (branch {branch})",
                      "versions": {}, "notes": "", "cols": cols, "source": "legacy-md",
                      "exact": True, "compile_s": ct})
    snaps.sort(key=lambda s: s["date"])
    keep = [r for r in load() if r.get("source") in ("measured", "rebuilt") or r["type"] == "event"]
    prev, n = {}, 0
    out = []
    for sn in snaps:
        cells, changed = [], []
        for c, d_ in sn["cols"].items():
            delta = []
            for (b, cpu), v in d_.items():
                if prev.get((c, b, cpu)) != v:
                    cell = [b, cpu, c, v[0], v[1], v[2]]
                    cs = sn.get("compile_s", {}).get((c, b, cpu))
                    if cs is not None:
                        cell.append(cs)
                    delta.append(cell)
                prev[(c, b, cpu)] = v
            if delta:
                changed.append(c)
                cells += delta
        if not cells:
            continue
        out.append({"v": SCHEMA, "type": "run", "id": sn["date"], "date": sn["date"], "source": sn["source"],
                    "note": sn["note"], "git": {"sha": sn["sha"], "branch": "", "dirty": []},
                    "env": {"versions": sn["versions"], "matrix_notes": sn["notes"]},
                    "ticks_exact": bool(sn.get("exact")), "columns": changed, "cells": cells})
        n += 1
    with open(HISTORY, "w", encoding="utf-8") as f:
        for r in out + keep:
            f.write(json.dumps(dict(r, v=SCHEMA), separators=(",", ":"), ensure_ascii=False) + "\n")
    print(f"imported {n} snapshots, kept {len(keep)} measured runs and events", file=sys.stderr)


def cmd_export(a):
    for r in load():
        write_record(a.dir, r)
    print(f"exported to {a.dir}", file=sys.stderr)


def cmd_join(a):
    for r in load_dir(a.dir):
        print(json.dumps(r, separators=(",", ":"), ensure_ascii=False))


def cmd_check(a):
    recs = load()
    runs = [r for r in recs if r["type"] == "run"]
    evs = [r for r in recs if r["type"] == "event"]
    dates = [r["date"] for r in recs]
    for r in recs:
        assert r.get("v") == SCHEMA and r["type"] in ("run", "event"), r.get("id")
    stray = [(r["id"], c[0], c[1]) for r in runs for c in r["cells"]
             if c[2] == "80cc-fp" and c[1] in gm.NO_IX]
    if stray:
        print(f"warning: {len(stray)} 80cc-fp cells on CPUs without IX (fp is sp there), e.g. {stray[0]}")
    print(f"{len(runs)} runs ({sum(len(r['cells']) for r in runs)} cells), {len(evs)} events")
    if dates:
        print("from", min(dates), "to", max(dates))
    if dates != sorted(dates):
        print("note: records are not in date order (a consumer should sort by date)")


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sp = p.add_subparsers(dest="cmd", required=True)
    r = sp.add_parser("run")
    r.add_argument("--note")
    r.add_argument("--columns")
    r.add_argument("--benches", nargs="*")
    r.add_argument("--cpus", nargs="*")
    r.add_argument("--out", help="write DIR/runs/<id>.json instead of appending to the history")
    r.set_defaults(f=cmd_run)
    e = sp.add_parser("event")
    e.add_argument("text")
    e.add_argument("--date")
    e.add_argument("--tag", action="append")
    e.add_argument("--compiler", action="append")
    e.add_argument("--cpus", nargs="*", help="the CPUs whose cells the event can change")
    e.add_argument("--commit", help="the commit that made the change")
    e.add_argument("--out", help="write DIR/events/<id>.json instead of appending to the history")
    e.set_defaults(f=cmd_event)
    x = sp.add_parser("export")
    x.add_argument("dir")
    x.set_defaults(f=cmd_export)
    j = sp.add_parser("join")
    j.add_argument("dir")
    j.set_defaults(f=cmd_join)
    il = sp.add_parser("import-legacy")
    il.add_argument("--md", nargs=3, metavar=("FILE", "DATE", "BRANCH"))
    il.set_defaults(f=cmd_import_legacy)
    sp.add_parser("check").set_defaults(f=cmd_check)
    a = p.parse_args()
    a.f(a)


if __name__ == "__main__":
    main()
