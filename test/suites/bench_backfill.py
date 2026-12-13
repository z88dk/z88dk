#!/usr/bin/env python3
"""Fill the benchmark history for the days before it was kept, for the 80cc-fp and
80cc-sp columns only.

    bench_backfill.py [--from 2026-05-19] [--until 2026-09-17] [--step 7] [--out DIR]
                      [--dry-run] [--keep]

For each weekly boundary it takes the newest commit on the 80cc line up to then
(branch 80cc_ir while that branch lasted, master after), builds the 80cc compiler of
that commit in a git worktree, and measures it. A point whose compiler and benchmark
sources are the same as the last one measured is skipped.

What is measured is NOT what ran that day: it is that day's compiler, its copt rules,
its headers and its benchmark sources, linked against TODAY'S libraries and run under
today's zcc and ticks. Ticks reproduce the originals closely (the 2026-06-14 matrix is
matched to 0.5%), bytes carry about 170 B of newer library. Each record says so
("source": "rebuilt") and names the commit.
"""
import argparse, datetime, json, os, re, shutil, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.realpath(__file__))
REPO = os.path.abspath(os.path.join(HERE, "../.."))
LINES = [("80cc_ir", "2026-06-15T23:59:59Z"), ("master", None)]
WORK = os.path.join(os.environ.get("TMPDIR", tempfile.gettempdir()), "bf")


def git(*a, cwd=REPO, check=True):
    r = subprocess.run(["git", "-C", cwd] + list(a), capture_output=True, text=True)
    if check and r.returncode:
        raise RuntimeError(r.stderr.strip())
    return r.stdout.strip()


_has = {}


def has(sha, path):
    if (sha, path) not in _has:
        _has[(sha, path)] = _has_now(sha, path)
    return _has[(sha, path)]


def _has_now(sha, path):
    return subprocess.run(["git", "-C", REPO, "cat-file", "-e", f"{sha}:{path}"],
                          capture_output=True).returncode == 0


def candidates():
    out = []
    for ref, last in LINES:
        for ln in git("log", "--first-parent", "--format=%H %cI", ref).splitlines():
            sha, date = ln.split()
            d = datetime.datetime.fromisoformat(date).astimezone(datetime.timezone.utc)
            if last and d > datetime.datetime.fromisoformat(last.replace("Z", "+00:00")):
                continue
            out.append((d, sha, ref))
    out.sort()
    return out


def pick(cands, boundary):
    """The newest candidate up to boundary that has an 80cc."""
    for d, sha, ref in reversed(cands):
        if d <= boundary and has(sha, "src/80cc/main.c"):
            return (d, sha, ref)
    return None


def benches_at(sha):
    """The harness's benchmarks that exist at sha (a directory holding a .c file)."""
    import gen_bench_matrix3 as gm
    have = set(git("ls-tree", "--name-only", f"{sha}:test/suites").splitlines())
    out = []
    for b in gm.BENCHES:
        if b in have and any(f.endswith(".c") for f in git("ls-tree", "--name-only", f"{sha}:test/suites/{b}").splitlines()):
            out.append(b)
    return out


def key(sha, benches):
    paths = ["src/80cc", "lib/80cc_rules.1", "include", "test/framework"] + \
            [f"test/suites/{b}" for b in benches]
    ids = []
    for p in paths:
        r = subprocess.run(["git", "-C", REPO, "rev-parse", f"{sha}:{p}"], capture_output=True, text=True)
        ids.append(r.stdout.strip() if r.returncode == 0 else "-")
    return ids


def prepare(sha):
    """Worktree at sha, the 80cc compiler built in it, and a tool root that uses that
    compiler, rules and headers with the current libraries, zcc and ticks."""
    wt = os.path.join(WORK, sha[:10])
    stage = os.path.join(WORK, "stage-" + sha[:10])
    if not os.path.isdir(wt):
        git("worktree", "add", "--detach", wt, sha)
    for d in sorted(os.listdir(os.path.join(REPO, "ext"))):
        src, dst = os.path.join(REPO, "ext", d), os.path.join(wt, "ext", d)
        if os.path.isdir(os.path.join(wt, "ext")) and not (os.path.exists(dst) and os.listdir(dst)):
            if os.path.isdir(dst) and not os.path.islink(dst):
                os.rmdir(dst)
            if not os.path.exists(dst):
                os.symlink(src, dst)
    r = subprocess.run(["make", "bin/z88dk-80cc"], cwd=wt, capture_output=True, text=True)
    if not os.path.exists(os.path.join(wt, "bin/z88dk-80cc")):
        raise RuntimeError("80cc did not build: " + "\n".join(r.stdout.splitlines()[-3:] + r.stderr.splitlines()[-3:]))
    shutil.rmtree(stage, ignore_errors=True)
    os.makedirs(os.path.join(stage, "bin"))
    os.makedirs(os.path.join(stage, "lib", "config"))
    for f in os.listdir(os.path.join(REPO, "bin")):
        os.symlink(os.path.join(REPO, "bin", f), os.path.join(stage, "bin", f))
    os.remove(os.path.join(stage, "bin", "z88dk-80cc"))
    shutil.copy(os.path.join(wt, "bin/z88dk-80cc"), os.path.join(stage, "bin"))
    for f in os.listdir(os.path.join(REPO, "lib")):
        if f not in ("config", "80cc_rules.1"):
            os.symlink(os.path.join(REPO, "lib", f), os.path.join(stage, "lib", f))
    for f in os.listdir(os.path.join(REPO, "lib/config")):
        os.symlink(os.path.join(REPO, "lib/config", f), os.path.join(stage, "lib/config", f))
    if os.path.exists(os.path.join(wt, "lib/80cc_rules.1")):
        shutil.copy(os.path.join(wt, "lib/80cc_rules.1"), os.path.join(stage, "lib"))
    os.symlink(os.path.join(wt, "include"), os.path.join(stage, "include"))
    main = open(os.path.join(wt, "src/80cc/main.c"), errors="replace").read()
    fpflag = "-Cc-fframe-pointer" if "frame-pointer" in main else "-Cc-frameix"
    return wt, stage, fpflag


def measure(wt, stage, fpflag, benches, tmp):
    env = dict(os.environ, MX_ROOT=stage, MX_SUITES=os.path.join(wt, "test/suites"),
               ZCCCFG=os.path.join(stage, "lib/config"), MX_FPFLAG=fpflag,
               MX_TMP=os.path.join(tmp, "mx"),
               PATH=os.path.join(stage, "bin") + ":" + os.environ["PATH"])
    os.makedirs(env["MX_TMP"], exist_ok=True)
    out = os.path.join(tmp, "out")
    r = subprocess.run([sys.executable, os.path.join(HERE, "bench_history.py"), "run",
                        "--columns", "80cc-fp,80cc-sp", "--benches"] + benches + ["--out", out],
                       env=env, capture_output=True, text=True)
    files = [f for f in os.listdir(os.path.join(out, "runs"))] if os.path.isdir(os.path.join(out, "runs")) else []
    if not files:
        raise RuntimeError("no record written: " + r.stderr[-300:])
    return json.load(open(os.path.join(out, "runs", files[0])))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--from", dest="start", default="2026-05-19")
    ap.add_argument("--until", default="2026-09-17")
    ap.add_argument("--step", type=int, default=7)
    ap.add_argument("--out", help="write DIR/runs/<id>.json instead of appending to the history")
    ap.add_argument("--dry-run", action="store_true")
    ap.add_argument("--keep", action="store_true", help="keep the worktrees")
    a = ap.parse_args()
    sys.path.insert(0, HERE)
    os.makedirs(WORK, exist_ok=True)
    cands = candidates()
    day = datetime.datetime.fromisoformat(a.start).replace(tzinfo=datetime.timezone.utc)
    end = datetime.datetime.fromisoformat(a.until).replace(tzinfo=datetime.timezone.utc) + datetime.timedelta(hours=23, minutes=59)
    last_key, seen, done = None, set(), 0
    while day <= end:
        day_b = day + datetime.timedelta(hours=23, minutes=59)
        c = pick(cands, day_b)
        day += datetime.timedelta(days=a.step)
        if not c or c[1] in seen:
            continue
        seen.add(c[1])
        d, sha, ref = c
        benches = benches_at(sha)
        if not benches:
            print(f"{sha[:10]} {d:%Y-%m-%d}: no benchmarks yet", file=sys.stderr)
            continue
        k = key(sha, benches)
        if k == last_key:
            print(f"{sha[:10]} {d:%Y-%m-%d}: same compiler and benchmarks as the last point", file=sys.stderr)
            continue
        last_key = k
        print(f"{sha[:10]} {d:%Y-%m-%d} ({ref}): {len(benches)} benchmarks", file=sys.stderr, flush=True)
        if a.dry_run:
            continue
        try:
            wt, stage, fpflag = prepare(sha)
            tmp = tempfile.mkdtemp(dir=WORK)
            rec = measure(wt, stage, fpflag, benches, tmp)
        except Exception as e:
            print(f"  skipped: {e}", file=sys.stderr)
            continue
        date = d.strftime("%Y-%m-%dT%H:%M:%SZ")
        rec.update({"id": date, "date": date, "source": "rebuilt",
                    "note": f"80cc as of {sha[:10]} ({ref}, {date[:10]}), rebuilt: that commit's compiler, copt rules, "
                            f"headers and benchmark sources against today's libraries, zcc and ticks",
                    "git": {"sha": sha[:10], "branch": ref, "dirty": []}})
        rec["env"]["recipe"] = {"compiler": sha[:10], "fpflag": fpflag, "libs": "current", "headers": "commit",
                                "rules": "commit", "benchmarks": "commit"}
        rec["env"]["rebuilt_at"] = datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
        import bench_history as bh
        bh.append(rec, out=a.out) if a.out else bh.append(rec)
        bad = sum(1 for x in rec["cells"] if x[5] != "OK")
        print(f"  recorded {len(rec['cells'])} cells, {bad} not OK", file=sys.stderr, flush=True)
        done += 1
        shutil.rmtree(tmp, ignore_errors=True)
        if not a.keep:
            git("worktree", "remove", "--force", wt, check=False)
            shutil.rmtree(stage, ignore_errors=True)
    print(f"{done} points recorded", file=sys.stderr)


if __name__ == "__main__":
    main()
