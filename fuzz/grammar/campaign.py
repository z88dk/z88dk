#!/usr/bin/env python3
"""Generate programs in batches and ledger differential failures.

Batch 1 is seeds 0..249 when the batch size is 250. Each later batch takes
the next block of seeds. A finished batch is recorded in ledger.json and is
not run again.
"""

from __future__ import annotations

import argparse
import json
import os
import shutil
import subprocess
import sys
import tempfile
from concurrent.futures import ProcessPoolExecutor, as_completed
from pathlib import Path

import cause
import gen
import minimize
import oracle
import screen

HERE = Path(__file__).resolve().parent
DEFAULT_LEDGER = HERE / "ledger.json"


def default_work() -> Path:
    raw = os.environ.get("Z88DK_FUZZ_WORK", "")
    if raw:
        return Path(raw)
    return HERE / "work"


def empty_ledger() -> dict:
    return {
        "batches_complete": 0,
        "batch_rows": [],
        "issues": [],
        "groups": [],
        "minimized_archive": "Z88DK_FUZZ_WORK/minimized",
    }


def load_ledger(path: Path) -> dict:
    if not path.is_file():
        return empty_ledger()
    data = json.loads(path.read_text(encoding="utf-8"))
    if any("shape_strict" in issue for issue in data.get("issues", [])):
        raise SystemExit(
            "ledger is the old exact-source ledger; move it aside before this rerun"
        )
    data.setdefault("batch_rows", [])
    data.setdefault("issues", [])
    data.setdefault("groups", [])
    data.setdefault("minimized_archive", "Z88DK_FUZZ_WORK/minimized")
    return data


def save_json(path: Path, data: dict) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    tmp = path.with_suffix(path.suffix + ".tmp")
    tmp.write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")
    tmp.replace(path)


def known_seeds(ledger: dict) -> set[int]:
    found = set()
    for issue in ledger["issues"]:
        found.add(int(issue["seed"]))
        for extra in issue.get("also_seeds", []):
            found.add(int(extra["seed"]))
    return found


def cumulative(ledger: dict) -> dict:
    rows = ledger["batch_rows"]
    return {
        "batches": len(rows),
        "tested": sum(row["tested"] for row in rows),
        "agree": sum(row["agree"] for row in rows),
        "disagree": sum(row["disagree"] for row in rows),
        "crash": sum(row["crash"] for row in rows),
        "hang": sum(row["hang"] for row in rows),
        "ub": sum(row.get("ub", 0) for row in rows),
        "runner_fail": sum(row.get("runner_fail", 0) for row in rows),
        "minimized": sum(row.get("minimized", 0) for row in rows),
        "exec_z80": sum(row.get("exec_z80", 0) for row in rows),
        "exec_8080": sum(row.get("exec_8080", 0) for row in rows),
        "exec_8085": sum(row.get("exec_8085", 0) for row in rows),
        "issues": len(ledger["issues"]),
        "groups": len(ledger.get("groups", [])),
    }


def render_counts(ledger: dict) -> str:
    totals = cumulative(ledger)
    lines = [
        f"Batches complete: {totals['batches']}",
        f"Programs tested: {totals['tested']}",
        f"Agree: {totals['agree']}",
        f"Disagree: {totals['disagree']}",
        f"Crash: {totals['crash']}",
        f"Hang: {totals['hang']}",
        f"Host UB rejected: {totals['ub']}",
        f"Runner failures: {totals['runner_fail']}",
        f"Minimized cases: {totals['minimized']}",
        f"Disagreements: {totals['disagree'] + totals['crash'] + totals['hang']}",
        f"Root-cause groups: {totals['groups']}",
        f"Z80 executions: {totals['exec_z80']}",
        f"8080 executions: {totals['exec_8080']}",
        f"8085 executions: {totals['exec_8085']}",
        "",
        "Minimized cases, disagreements, and root-cause groups are three different counts.",
        "A root-cause group is one config-pair plus one primary feature. It is not one minimized file.",
        "",
        "| batch | tested | agree | disagree | crash | hang | minimized | groups so far |",
        "| --- | --- | --- | --- | --- | --- | --- | --- |",
    ]
    for row in ledger["batch_rows"]:
        lines.append(
            "| {batch} | {tested} | {agree} | {disagree} | {crash} | {hang} | {minimized} | {root_groups} |".format(
                **row
            )
        )
    tool = "not recorded yet"
    if ledger["batch_rows"]:
        tool = ledger["batch_rows"][-1].get("toolchain", tool)
    lines.append("")
    lines.append(f"Toolchain: {tool}")
    seen = []
    for name, _args, ticks in oracle.load_configs():
        cpu = oracle.cpu_of(name, ticks)
        if cpu not in seen:
            seen.append(cpu)
    lines.append("CPU coverage: " + ", ".join(seen))
    return "\n".join(lines)


def render_issues(ledger: dict) -> str:
    lines = [
        "# Grammar fuzz root-cause groups",
        "",
        "One row is one root-cause group, not one minimized program.",
        "The group key is the configs that differ from the host, the symptom, and the primary feature.",
        "",
        f"Minimized cases: {len(ledger['issues'])}",
        f"Root-cause groups: {len(ledger.get('groups', []))}",
        "",
        "| group | key | cases | representative seed | host |",
        "| --- | --- | --- | --- | --- |",
    ]
    groups = ledger.get("groups", [])
    if not groups:
        lines.append("| | | | | |")
    for group in groups:
        key = group.get("key", "").replace("|", "/")
        lines.append(
            f"| {group['id']} | {key} | {group['cases']} | {group['representative_seed']} | {group.get('host', '')} |"
        )
    lines.append("")
    return "\n".join(lines)


def refresh_docs(ledger: dict) -> None:
    issues = HERE / "issues.md"
    issues.write_text(render_issues(ledger), encoding="utf-8")
    readme = HERE / "README.md"
    text = readme.read_text(encoding="utf-8")
    start = "<!-- counts -->"
    end = "<!-- /counts -->"
    if start not in text or end not in text:
        raise SystemExit("README.md is missing counts markers")
    pre, rest = text.split(start, 1)
    _, post = rest.split(end, 1)
    updated = pre + start + "\n" + render_counts(ledger) + "\n" + end + post
    readme.write_text(updated, encoding="utf-8")


def persist(ledger: dict, path: Path) -> None:
    save_json(path, ledger)
    refresh_docs(ledger)


def host_token(src: str) -> str:
    """Host gcc checksum, or UB, FAIL, or HOST-TIMEOUT.

    gcc -fsanitize=undefined uses the host's 32-bit int. Call
    screen.target_width_screen first. A UB result here is host UB that the
    16-bit model did not already reject.
    """
    if screen.target_width_screen(src) == "ub":
        return "UB"
    gcc = shutil.which("gcc")
    if gcc is None:
        return "FAIL"
    try:
        with tempfile.TemporaryDirectory(prefix="gfuzz-host-") as tmp:
            folder = Path(tmp)
            prog = folder / "prog.c"
            binary = folder / "prog"
            prog.write_text(src, encoding="utf-8")
            compiled = subprocess.run(
                [
                    gcc,
                    "-std=c11",
                    "-O1",
                    "-fsanitize=undefined",
                    "-fno-sanitize-recover=undefined",
                    "-o",
                    str(binary),
                    str(prog),
                ],
                capture_output=True,
                text=True,
                encoding="utf-8",
                errors="replace",
                check=False,
            )
            if compiled.returncode != 0 or not binary.is_file():
                return "FAIL"
            ran = subprocess.run(
                [str(binary)],
                capture_output=True,
                text=True,
                encoding="utf-8",
                errors="replace",
                timeout=3,
                check=False,
            )
    except subprocess.TimeoutExpired:
        return "HOST-TIMEOUT"
    except OSError:
        return "FAIL"
    blob = ran.stderr + "\n" + ran.stdout
    if ran.returncode != 0 and "runtime error" in blob:
        return "UB"
    token = ""
    for line in ran.stdout.splitlines():
        line = line.strip().lower()
        if oracle.HEX_RE.fullmatch(line):
            token = line
    if not token:
        return "FAIL"
    return token


def host_screen(src: str) -> str:
    """Return ok, ub, or reject.

    ub covers the 16-bit shift and union model and host UBSan. reject means
    the host compiler did not produce a binary. Host UBSan does not model a
    16-bit int; screen.target_width_screen does. A missing gcc compiler is
    not treated as a reject: the target matrix still runs.
    """
    if screen.target_width_screen(src) == "ub":
        return "ub"
    if shutil.which("gcc") is None:
        return "ok"
    token = host_token(src)
    if token == "UB":
        return "ub"
    if token == "FAIL":
        return "reject"
    return "ok"


def test_seed(seed: int, corpus: str) -> dict:
    text = gen.generate(seed)
    path = Path(corpus) / f"{seed}.c"
    path.write_text(text, encoding="utf-8")
    digest = gen.sha256_text(text)
    try:
        result = oracle.run_diff(path, inner_jobs=1, timeout=900)
    except subprocess.TimeoutExpired as exc:
        return {
            "seed": seed,
            "kind": "runner_fail",
            "rows": None,
            "sha256": digest,
            "returncode": None,
            "stdout": exc.stdout or "",
            "stderr": "timeout",
        }
    rows = result["rows"]
    kind = result["kind"] if rows else "runner_fail"
    return {
        "seed": seed,
        "kind": kind,
        "rows": rows,
        "sha256": digest,
        "returncode": result["returncode"],
        "stdout": result["stdout"],
        "stderr": result["stderr"],
    }


def contract_holds(row: dict) -> bool:
    rows = row["rows"]
    if not rows:
        return False
    tokens = [token for _, token in rows]
    differ = len(set(tokens)) > 1
    if row.get("host_only"):
        return row["returncode"] == 0 and not differ
    if differ:
        return row["returncode"] == 3
    # Foundations and the grammar stub exit 1 when every row is CRASH or
    # TIMEOUT. A shared hex checksum is still exit 0.
    if tokens[0] in ("CRASH", "TIMEOUT"):
        return row["returncode"] == 1
    return row["returncode"] == 0


def next_id(ledger: dict) -> str:
    return f"G{len(ledger['issues']) + 1:03d}"


def disagree_cpus(rows) -> str:
    """CPUs whose token differs from the first configuration."""
    if not rows:
        return ""
    base = rows[0][1]
    found = []
    for name, token in rows:
        if token == base:
            continue
        cpu = oracle.cpu_of(name)
        if cpu not in found:
            found.append(cpu)
    return ",".join(found)


def count_execs(results: list[dict]) -> dict[str, int]:
    execs = {"z80": 0, "8080": 0, "8085": 0}
    for row in results:
        for name, _token in row.get("rows") or []:
            cpu = oracle.cpu_of(name)
            if cpu not in execs:
                execs[cpu] = 0
            execs[cpu] += 1
    return execs


def write_sidecar(work: Path, issue: dict, src_name: str) -> None:
    lines = [
        f"seed: {issue['seed']}",
        f"kind: {issue['kind']}",
        f"group: {issue['group']}",
        f"host: {issue['host']}",
        f"wrong: {','.join(issue['wrong'])}",
        f"origin-sha256: {issue['origin_sha256']}",
        "",
    ]
    for name, token in issue["tokens"]:
        lines.append(f"CONFIG {name} CHECKSUM {token}")
    lines.append("")
    lines.extend(oracle.invocation_lines(src_name))
    lines.append("")
    path = work / "minimized" / f"{issue['id']}.txt"
    path.write_text("\n".join(lines), encoding="utf-8")


def _remember_group(ledger: dict, issue: dict) -> str:
    for group in ledger["groups"]:
        if group["key"] == issue["group"]:
            group["cases"] += 1
            group["seeds"].append(issue["seed"])
            return "old"
    ledger["groups"].append(
        {
            "id": f"R{len(ledger['groups']) + 1:02d}",
            "key": issue["group"],
            "wrong": issue["wrong"],
            "primary": issue["primary"],
            "symptom": issue["symptom"],
            "cases": 1,
            "seeds": [issue["seed"]],
            "representative_seed": issue["seed"],
            "host": issue["host"],
        }
    )
    return "new"


def record_issue(ledger: dict, work: Path, seed: int, digest: str, kind: str, rows, src: str, host: str, note: str) -> str:
    """Store one minimized case and fold it into a root-cause group.

    The minimized source stays under the work directory. The ledger keeps the
    group key, the host checksum, and which configs differ from the host.
    """
    ident = next_id(ledger)
    if oracle.HEX_RE.fullmatch(host or ""):
        key = cause.group_key(src, list(rows), host)
        wrong = list(cause.wrong_roles(list(rows), host))
    else:
        base = rows[0][1] if rows else ""
        key = cause.group_key(src, list(rows), base) + "|no-host"
        wrong = []
        note = (note + ", " if note else "") + "host-unresolved"
    feats = cause.features_of(src)
    issue = {
        "id": ident,
        "kind": kind,
        "repro": "",
        "seed": seed,
        "origin_sha256": digest,
        "host": host,
        "wrong": wrong,
        "group": key,
        "primary": cause.primary_of(feats),
        "symptom": cause.symptom_of(list(rows)),
        "features": list(feats),
        "tokens": [list(item) for item in rows],
        "cpus": disagree_cpus(rows),
        "notes": note,
    }
    dest = work / "minimized" / f"{ident}.c"
    dest.parent.mkdir(parents=True, exist_ok=True)
    dest.write_text(src, encoding="utf-8")
    write_sidecar(work, issue, dest.name)
    ledger["issues"].append(issue)
    return _remember_group(ledger, issue)


def minimize_case(seed: int, corpus: Path, work: Path, inner_jobs: int, keep: tuple) -> tuple[str, bool, tuple]:
    src = (corpus / f"{seed}.c").read_text(encoding="utf-8")
    if gen.sha256_text(src) != gen.sha256_text(gen.generate(seed)):
        raise SystemExit(f"seed {seed} does not regenerate")
    return minimize.minimize(
        src,
        keep,
        work / f"min-cache-{seed % 8}",
        inner_jobs=inner_jobs,
    )


def run_batch(batch_no: int, batch_size: int, jobs: int, work: Path, ledger: dict, ledger_path: Path, dry_run: bool) -> dict:
    if any(row["batch"] == batch_no for row in ledger["batch_rows"]):
        print(f"batch {batch_no} already recorded", flush=True)
        return cumulative(ledger)
    start = (batch_no - 1) * batch_size
    seeds = list(range(start, start + batch_size))
    corpus = work / "corpus" / f"batch-{batch_no:03d}"
    corpus.mkdir(parents=True, exist_ok=True)
    cache_path = work / f"batch-{batch_no:03d}-results.json"
    if cache_path.is_file():
        results = json.loads(cache_path.read_text(encoding="utf-8"))
        print(f"batch {batch_no} loaded {len(results)} cached results", flush=True)
    else:
        results = []
        workers = max(1, jobs)
        with ProcessPoolExecutor(max_workers=workers) as pool:
            futures = [pool.submit(test_seed, seed, str(corpus)) for seed in seeds]
            done = 0
            for fut in as_completed(futures):
                results.append(fut.result())
                done += 1
                if done % 25 == 0 or done == len(seeds):
                    print(f"batch {batch_no} tested {done}/{len(seeds)}", flush=True)
        results.sort(key=lambda row: row["seed"])
        save_json(cache_path, results)
    counts = {"agree": 0, "disagree": 0, "crash": 0, "hang": 0, "ub": 0, "runner_fail": 0}
    contract_bad = 0
    for row in results:
        kind = row["kind"]
        if kind not in counts:
            kind = "runner_fail"
            row["kind"] = kind
        if kind == "runner_fail" or not row.get("rows"):
            counts[row["kind"]] += 1
            continue
        text = gen.generate(row["seed"])
        host = host_token(text)
        row["host"] = host
        tokens = [token for _name, token in row["rows"]]
        if (
            row["kind"] == "agree"
            and oracle.HEX_RE.fullmatch(host or "")
            and tokens
            and len(set(tokens)) == 1
            and tokens[0] != host
        ):
            row["kind"] = "disagree"
            row["host_only"] = True
        if row["kind"] in ("disagree", "crash", "hang") and host == "UB":
            row["kind"] = "ub"
            (work / "ub").mkdir(parents=True, exist_ok=True)
            (work / "ub" / f"{row['seed']}.c").write_text(text, encoding="utf-8")
        if not contract_holds(row):
            contract_bad += 1
        counts[row["kind"]] += 1
    if contract_bad:
        print(f"batch {batch_no} contract mismatches: {contract_bad}", flush=True)
    if counts["runner_fail"] > 10:
        raise SystemExit(f"batch {batch_no} stopped: {counts['runner_fail']} runner failures")
    execs = count_execs(results)
    minimized = 0
    new_groups = 0
    seen = known_seeds(ledger)
    inner = 1
    pending = []
    for row in results:
        if row["kind"] not in ("disagree", "crash", "hang"):
            continue
        if row["seed"] in seen:
            minimized += 1
            continue
        pending.append(row)
    shrunk = {}
    if pending:
        workers = max(1, jobs)
        print(f"batch {batch_no} minimizing {len(pending)}", flush=True)
        with ProcessPoolExecutor(max_workers=workers) as pool:
            futures = {
                pool.submit(
                    minimize_case,
                    row["seed"],
                    corpus,
                    work,
                    inner,
                    tuple(tuple(item) for item in row["rows"]),
                ): row
                for row in pending
            }
            done = 0
            for fut in as_completed(futures):
                row = futures[fut]
                shrunk[row["seed"]] = fut.result()
                done += 1
                if done % 10 == 0 or done == len(pending):
                    print(f"batch {batch_no} minimized {done}/{len(pending)}", flush=True)
    for row in pending:
        reduced, exhausted, rows = shrunk[row["seed"]]
        screened = host_screen(reduced)
        host = row.get("host", "")
        if screened == "ub":
            reduced = gen.generate(row["seed"])
            rows = [tuple(item) for item in row["rows"]]
            note = "minimized-form-failed-target-screen"
        elif screened == "reject":
            reduced = gen.generate(row["seed"])
            rows = [tuple(item) for item in row["rows"]]
            note = "minimized-form-failed-host-compile"
        else:
            note = "minimize-budget-hit" if exhausted else ""
            host = host_token(reduced)
        if row.get("host_only"):
            note = (note + ", " if note else "") + "all-configs-differ-from-host"
        kind = {"disagree": "miscompile", "crash": "crash", "hang": "hang"}[row["kind"]]
        if dry_run:
            print(f"dry-run {kind} seed {row['seed']} {cause.group_key(reduced, list(rows), host)}", flush=True)
            minimized += 1
            continue
        status = record_issue(
            ledger,
            work,
            row["seed"],
            row["sha256"],
            kind,
            list(rows),
            reduced,
            host,
            note,
        )
        minimized += 1
        if status == "new":
            new_groups += 1
        seen.add(row["seed"])
        if minimized % 5 == 0:
            persist(ledger, ledger_path)
    if not dry_run:
        ledger["batch_rows"].append(
            {
                "batch": batch_no,
                "tested": len(results),
                "agree": counts["agree"],
                "disagree": counts["disagree"],
                "crash": counts["crash"],
                "hang": counts["hang"],
                "ub": counts["ub"],
                "runner_fail": counts["runner_fail"],
                "minimized": minimized,
                "new_groups": new_groups,
                "root_groups": len(ledger.get("groups", [])),
                "exec_z80": execs.get("z80", 0),
                "exec_8080": execs.get("8080", 0),
                "exec_8085": execs.get("8085", 0),
                "toolchain": oracle.provenance(),
                "contract_bad": contract_bad,
            }
        )
        ledger["batches_complete"] = len(ledger["batch_rows"])
        persist(ledger, ledger_path)
    totals = cumulative(ledger) if not dry_run else {
        "tested": len(results),
        "agree": counts["agree"],
        "disagree": counts["disagree"],
        "crash": counts["crash"],
        "hang": counts["hang"],
        "minimized": minimized,
        "groups": new_groups,
        "exec_z80": execs.get("z80", 0),
        "exec_8080": execs.get("8080", 0),
        "exec_8085": execs.get("8085", 0),
    }
    print(
        "batch {batch} done: tested={tested} agree={agree} disagree={disagree} "
        "crash={crash} hang={hang} minimized={minimized} groups={groups} "
        "exec_z80={exec_z80} exec_8080={exec_8080} exec_8085={exec_8085}".format(
            batch=batch_no, **totals
        ),
        flush=True,
    )
    return totals


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description="Run grammar differential fuzz batches.")
    ap.add_argument("--batch", type=int)
    ap.add_argument("--from-batch", type=int)
    ap.add_argument("--to-batch", type=int, default=8)
    ap.add_argument("--batch-size", type=int, default=250)
    ap.add_argument("--jobs", type=int, default=4)
    ap.add_argument("--work", type=Path, default=None)
    ap.add_argument("--ledger", type=Path, default=DEFAULT_LEDGER)
    ap.add_argument("--dry-run", action="store_true")
    args = ap.parse_args(argv)
    if args.work is None:
        args.work = default_work()
    if args.batch is not None:
        batches = [args.batch]
    elif args.from_batch is not None:
        batches = list(range(args.from_batch, args.to_batch + 1))
    else:
        ap.error("pass --batch or --from-batch")
        return 2
    if not args.dry_run:
        oracle.toolchain_record()
        os.environ["Z88DK_FUZZ_PROVENANCE_OK"] = "1"
    ledger = empty_ledger() if args.dry_run else load_ledger(args.ledger)
    args.work.mkdir(parents=True, exist_ok=True)
    for number in batches:
        run_batch(number, args.batch_size, args.jobs, args.work, ledger, args.ledger, args.dry_run)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
