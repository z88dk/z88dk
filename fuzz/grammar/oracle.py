#!/usr/bin/env python3
"""Call the differential runner and classify its CONFIG lines.

The runner is fuzz/foundations/run-diff.sh when that file exists. Until the
foundations block lands, fuzz/grammar/run-diff.sh is the stub with the same
contract.
"""

from __future__ import annotations

import hashlib
import os
import re
import subprocess
from pathlib import Path

CONFIG_RE = re.compile(r"^CONFIG\s+(\S+)\s+CHECKSUM\s+(\S+)\s*$")
HEX_RE = re.compile(r"^[0-9a-fA-F]{8}$")
HERE = Path(__file__).resolve().parent


def repo_root() -> Path:
    return HERE.parents[1]


def runner_path() -> Path:
    found = repo_root() / "fuzz" / "foundations" / "run-diff.sh"
    if found.is_file():
        return found
    return HERE / "run-diff.sh"


def using_stub() -> bool:
    return runner_path().parent == HERE


def load_configs() -> list[tuple[str, str, str]]:
    rows = []
    for line in (HERE / "configs.txt").read_text(encoding="utf-8").splitlines():
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        parts = [part.strip() for part in line.split("|")]
        name = parts[0]
        args = parts[1] if len(parts) > 1 else ""
        ticks = parts[2] if len(parts) > 2 and parts[2] else "-mz80"
        rows.append((name, args, ticks))
    return rows


def cpu_of(name: str, ticks: str = "") -> str:
    blob = f"{name} {ticks}"
    if "8085" in blob:
        return "8085"
    if "8080" in blob:
        return "8080"
    return "z80"


def invocation_lines(src_name: str = "prog.c") -> list[str]:
    lines = [
        "export PATH=<z88dk>/bin:$PATH",
        "export ZCCCFG=<z88dk>/lib/config",
    ]
    for name, args, ticks in load_configs():
        lines.append(f"# {name}")
        lines.append(f"zcc +test {args} {src_name} -o prog.bin")
        lines.append(f"z88dk-ticks {ticks} -counter 20000000 prog.bin")
    return lines


def parse_output(text: str, minimum: int = 5) -> list[tuple[str, str]] | None:
    rows = []
    for line in text.splitlines():
        match = CONFIG_RE.match(line.strip())
        if not match:
            continue
        name, token = match.group(1), match.group(2)
        if HEX_RE.fullmatch(token):
            token = token.lower()
        rows.append((name, token))
    if len(rows) < minimum:
        return None
    return rows


def classify(rows: list[tuple[str, str]]) -> str:
    tokens = [token for _, token in rows]
    hexes = [token for token in tokens if HEX_RE.fullmatch(token)]
    if len(set(hexes)) >= 2:
        return "disagree"
    if any(token == "CRASH" for token in tokens):
        return "crash"
    if any(token == "TIMEOUT" for token in tokens):
        return "hang"
    return "agree"


def partition(rows: list[tuple[str, str]]) -> str:
    groups: dict[str, list[str]] = {}
    order: list[str] = []
    for name, token in rows:
        if token not in groups:
            order.append(token)
            groups[token] = []
        groups[token].append(name)
    return "; ".join(f"{','.join(groups[token])}={token}" for token in order)


def run_diff(
    src: Path,
    inner_jobs: int = 1,
    detail: Path | None = None,
    timeout: int = 240,
    only: str | None = None,
) -> dict:
    env = os.environ.copy()
    env["Z88DK_FUZZ_INNER_JOBS"] = str(inner_jobs)
    if only:
        env["Z88DK_FUZZ_ONLY"] = only
    if detail is not None:
        detail.mkdir(parents=True, exist_ok=True)
        env["Z88DK_FUZZ_DETAIL_DIR"] = str(detail)
    proc = subprocess.run(
        [str(runner_path()), str(src.resolve())],
        capture_output=True,
        text=True,
        encoding="utf-8",
        errors="replace",
        timeout=timeout,
        env=env,
        check=False,
    )
    if only:
        minimum = 1
    elif using_stub():
        minimum = len(load_configs())
    else:
        minimum = 2
    rows = parse_output(proc.stdout, minimum=minimum)
    return {
        "rows": rows,
        "returncode": proc.returncode,
        "stdout": proc.stdout,
        "stderr": proc.stderr,
        "kind": classify(rows) if rows else None,
    }


_SOURCE_DIRS = (
    "src/sccz80",
    "src/80cc",
    "src/zcc",
    "src/z80asm",
    "src/copt",
    "src/ucpp",
    "src/zpragma",
    "src/common",
)
_SOURCE_SUFFIXES = {".c", ".h", ".cpp", ".cxx"}
_BIN_NAMES = ("zcc", "z88dk-sccz80", "z88dk-80cc")


def _sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for chunk in iter(lambda: handle.read(1 << 16), b""):
            digest.update(chunk)
    text = digest.hexdigest()
    if len(text) != 64:
        raise SystemExit(f"missing hash for {path.name}")
    return text


def _newest_source(root: Path) -> float:
    newest = 0.0
    for rel in _SOURCE_DIRS:
        base = root / rel
        if not base.is_dir():
            continue
        for dirpath, _dirs, files in os.walk(base):
            for name in files:
                if Path(name).suffix not in _SOURCE_SUFFIXES:
                    continue
                mtime = (Path(dirpath) / name).stat().st_mtime
                if mtime > newest:
                    newest = mtime
    header = root / "src" / "config.h"
    if header.is_file():
        newest = max(newest, header.stat().st_mtime)
    if newest <= 0:
        raise SystemExit("compiler source tree is missing; cannot check binary age")
    return newest


def toolchain_record() -> dict:
    """Hashes and git HEAD for the binaries this campaign is allowed to run.

    The worktree `bin/` is refused. A binary older than the compiler sources
    is refused. A missing binary is a missing hash and is refused.
    """
    raw = os.environ.get("Z88DK_FUZZ_BIN", "")
    if not raw:
        raise SystemExit("Z88DK_FUZZ_BIN is unset; refusing the worktree bin/")
    root = repo_root()
    bin_dir = Path(raw).resolve()
    stale = (root / "bin").resolve()
    if bin_dir == stale:
        raise SystemExit("Z88DK_FUZZ_BIN is the worktree bin/; refusing stale prebuilt tools")
    newest = _newest_source(root)
    hashes = {}
    for name in _BIN_NAMES:
        path = bin_dir / name
        if not path.is_file():
            raise SystemExit(f"missing toolchain binary {name}; hash is unavailable")
        if path.stat().st_mtime + 0.001 < newest:
            raise SystemExit(f"{name} is older than compiler source; rebuild the toolchain")
        hashes[name] = _sha256_file(path)
    head = subprocess.run(
        ["git", "-C", str(root), "rev-parse", "HEAD"],
        capture_output=True,
        text=True,
        encoding="utf-8",
        check=False,
    )
    if head.returncode != 0 or len(head.stdout.strip()) < 7:
        raise SystemExit("git HEAD is unavailable for toolchain provenance")
    return {
        "git_head": head.stdout.strip(),
        "sha256": hashes,
        "configs": [name for name, _args, _ticks in load_configs()],
        "sanitizer": "yes",
        "oracle": "grammar-run-diff",
    }


def provenance() -> str:
    rec = toolchain_record()
    hashes = rec["sha256"]
    return (
        f"git={rec['git_head']}; "
        f"zcc={hashes['zcc']}; "
        f"sccz80={hashes['z88dk-sccz80']}; "
        f"80cc={hashes['z88dk-80cc']}; "
        f"configs={','.join(rec['configs'])}; "
        f"sanitizer={rec['sanitizer']}; "
        f"oracle={rec['oracle']}"
    )
