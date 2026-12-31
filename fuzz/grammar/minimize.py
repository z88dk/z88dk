#!/usr/bin/env python3
"""Shrink a generated program while the config disagreement survives.

Each statement region is deleted in turn. A deletion stays when the two
differing configurations still disagree. The hex values may change. A crash
stays a crash and a timeout stays a timeout.

Hex constants may then be folded to 0 or 1 when the disagreement remains.
Expression peeling is not used. It can assign a pointer to an integer.
"""

from __future__ import annotations

import hashlib
import os
import re
from pathlib import Path

import gen
import oracle

OPS2 = ("<<", ">>", "<=", ">=", "==", "!=")
OPS1 = ("+", "-", "*", "/", "%", "^", "&", "|", "<", ">")
CACHE: dict[str, tuple | None] = {}


def signature_of(rows: list[tuple[str, str]] | None) -> tuple | None:
    if rows is None:
        return None
    return tuple(rows)


def _cached_rows(src: str, work: Path, inner_jobs: int, only: str | None) -> tuple | None:
    key = hashlib.sha256((src + "\n" + (only or "*")).encode("utf-8")).hexdigest()
    if key in CACHE:
        return CACHE[key]
    path = work / f"t-{key[:16]}-{os.getpid()}.c"
    path.write_text(src, encoding="utf-8")
    try:
        result = oracle.run_diff(path, inner_jobs=inner_jobs, only=only, timeout=900)
    except Exception:
        CACHE[key] = None
        return None
    finally:
        path.unlink(missing_ok=True)
    rows = signature_of(result["rows"])
    CACHE[key] = rows
    return rows


def _focus(keep: tuple) -> str | None:
    """Two config names whose tokens differ. None when every token matches.

    Prefer a same-compiler Z80 versus 8080 or 8085 split so a CPU-only
    mismatch is the one the shrink preserves.
    """
    rows = list(keep)
    if len({token for _name, token in rows}) < 2:
        return None
    by_name = dict(rows)
    for cpu in ("8080", "8085"):
        for name, token in rows:
            if oracle.cpu_of(name) != cpu:
                continue
            compiler = name.split("-", 1)[0]
            z80_name = ""
            for other, _other_token in rows:
                if other.split("-", 1)[0] == compiler and oracle.cpu_of(other) == "z80":
                    z80_name = other
                    break
            if z80_name and by_name[z80_name] != token:
                return f"{z80_name},{name}"
            base = rows[0][0]
            if by_name[base] != token:
                return f"{base},{name}"
    groups: dict[str, str] = {}
    for name, token in rows:
        groups.setdefault(token, name)
    return ",".join(list(groups.values())[:2])


def delete_one(parts: list[str], test) -> list[str]:
    """Drop each statement whose removal still fails the test.

    Walk from the end so a later checksum fold is removed before the store
    that it observes, when the earlier statements already disagree.
    """
    current = list(parts)
    index = len(current) - 1
    while index >= 0:
        trial = current[:index] + current[index + 1 :]
        if test(trial):
            current = trial
        index -= 1
    return current


def _in_comment_or_string(src: str, idx: int) -> bool:
    line_start = src.rfind("\n", 0, idx) + 1
    if src[line_start:idx].count('"') % 2 == 1:
        return True
    last_open = src.rfind("/*", 0, idx)
    last_close = src.rfind("*/", 0, idx)
    return last_open > last_close


def _rhs_guard(src: str, start: int) -> bool:
    j = start - 1
    while j >= 0 and src[j] in " \t\n":
        j -= 1
    if j < 0:
        return False
    if src[max(0, j - 1) : j + 1] in ("<<", ">>"):
        return True
    return src[j] in "/%"


def _find_op(inner: str, op: str) -> int:
    start = 0
    while True:
        index = inner.find(op, start)
        if index < 0:
            return -1
        if index == 0:
            start = 1
            continue
        nxt = inner[index + len(op) : index + len(op) + 1]
        prev = inner[index - 1 : index]
        if op in ("<", ">") and nxt == op:
            start = index + 1
            continue
        if op == ">" and prev == ">":
            start = index + 1
            continue
        return index


def _operands(inner: str) -> list[str]:
    if "<<" in inner or ">>" in inner:
        return []
    if "?" in inner and ":" in inner:
        qmark = inner.find("?")
        colon = inner.find(":", qmark + 1)
        if qmark > 0 and colon > qmark:
            left = inner[qmark + 1 : colon].strip()
            right = inner[colon + 1 :].strip()
            if left and right and "?" not in left and "?" not in right:
                if ":" not in left and ":" not in right:
                    return [left, right]
        return []
    for op in OPS2:
        index = _find_op(inner, op)
        if index > 0:
            left = inner[:index].strip()
            right = inner[index + len(op) :].strip()
            if left and right:
                return [left, right]
            return []
    for op in OPS1:
        index = _find_op(inner, op)
        if index > 0:
            left = inner[:index].strip()
            right = inner[index + len(op) :].strip()
            if left and right and _find_op(left, op) < 0 and _find_op(right, op) < 0:
                return [left, right]
            return []
    return []


def _innermost(src: str) -> list[tuple[int, int, str]]:
    spans = []
    stack: list[int] = []
    for index, ch in enumerate(src):
        if ch == "(":
            stack.append(index)
        elif ch == ")" and stack:
            start = stack.pop()
            inner = src[start + 1 : index]
            if "(" not in inner and ")" not in inner:
                spans.append((start, index + 1, inner))
    return spans


def _simplify(src: str, test_src, steps: int) -> str:
    """Peel operands inside the deletable region only, with a small trial cap."""
    current = src
    for _ in range(steps):
        begin = current.find("/* BEGIN-REGIONS */")
        end_mark = current.find("/* END-REGIONS */")
        changed = False
        trials = 0
        spans = _innermost(current)
        for start, end, inner in spans:
            if begin < 0 or not (begin < start < end_mark):
                continue
            if _in_comment_or_string(current, start):
                continue
            if _rhs_guard(current, start):
                continue
            if any(ch in inner for ch in "{;}"):
                continue
            for cand in _operands(inner):
                if trials >= 24:
                    return current
                trials += 1
                if len(cand) >= (end - start):
                    continue
                trial = current[:start] + cand + current[end:]
                if test_src(trial):
                    current = trial
                    changed = True
                    break
            if changed:
                break
        if not changed:
            break
    return current


def _klass(token: str) -> str:
    if oracle.HEX_RE.fullmatch(token):
        return "hex"
    return token


def _focus_ok(rows: tuple | None, keep: tuple, names: list[str]) -> bool:
    if rows is None:
        return False
    got = dict(rows)
    wanted = dict(keep)
    if any(name not in got for name in names):
        return False
    for name in names:
        if _klass(got[name]) != _klass(wanted[name]):
            return False
    left, right = names
    return (got[left] == got[right]) == (wanted[left] == wanted[right])


def _strip_unused(src: str) -> str:
    main = src.split("int main", 1)[-1]
    if "ft[" in main or "op0(" in main or "op1(" in main or "op2(" in main or "op3(" in main:
        return src
    text = re.sub(
        r"static uint32_t op\d\(uint32_t x\) \{\n    return .*?;\n\}\n",
        "",
        src,
    )
    text = re.sub(
        r"static uint32_t \(\*const ft\[4\]\)\(uint32_t\) = \{[^}]*\};\n",
        "",
        text,
    )
    return text


_HEX_CONST = re.compile(r"0x[0-9a-fA-F]+(ull|u)")


def _fold_constants(src: str, test_src) -> str:
    """Fold hex constants inside the deletable region only."""
    begin_mark = "/* BEGIN-REGIONS */"
    end_mark = "/* END-REGIONS */"
    current = src
    trials = 0
    while trials < 16:
        begin = current.find(begin_mark)
        end = current.find(end_mark)
        if begin < 0 or end < begin:
            return current
        region_lo = begin + len(begin_mark)
        changed = False
        for match in _HEX_CONST.finditer(current):
            if not (region_lo <= match.start() < end):
                continue
            if _in_comment_or_string(current, match.start()):
                continue
            suffix = match.group(1)
            before = current[: match.start()].rstrip()
            cast = before.endswith("(uint32_t)") or before.endswith("(uint64_t)")
            if suffix == "ull":
                replacements = ("0ull", "1ull")
            elif cast:
                replacements = ("0u", "1u")
            else:
                replacements = ("((uint32_t)0u)", "((uint32_t)1u)")
            for repl in replacements:
                if repl == match.group(0):
                    continue
                if trials >= 16:
                    return current
                trials += 1
                trial = current[: match.start()] + repl + current[match.end() :]
                if test_src(trial):
                    current = trial
                    changed = True
                    break
            if changed:
                break
        if not changed:
            break
    return current


def minimize(
    src: str,
    keep: tuple,
    work: Path,
    inner_jobs: int = 2,
    budget: int = 70,
) -> tuple[str, bool, tuple]:
    """Return the reduced source, whether the call budget was exhausted, and the full rows.

    Search uses two differing configurations when the stub honours
    Z88DK_FUZZ_ONLY. The result is kept when that pair still disagrees on a
    full run. Other configurations may move.
    """
    work.mkdir(parents=True, exist_ok=True)
    calls = {"n": 0}
    only = _focus(keep)
    prefix, parts, suffix = gen.split_regions(src)
    limit = max(budget, len(parts) + 40)

    def rows_for(text: str, restrict: str | None):
        calls["n"] += 1
        if calls["n"] > limit:
            return None
        return _cached_rows(text, work, inner_jobs, restrict)

    def accept(text: str, restrict: str | None) -> bool:
        rows = rows_for(text, restrict)
        if not restrict:
            return False
        return _focus_ok(rows, keep, restrict.split(","))

    def parts_ok(trial: list[str]) -> bool:
        return accept(gen.join_regions(prefix, trial, suffix), only)

    reduced_parts = delete_one(parts, parts_ok) if only else list(parts)
    text = gen.join_regions(prefix, reduced_parts, suffix)
    # Expression peeling can turn a pointer operand into an integer store.
    # Statement deletion and constant folding keep the program well typed.
    if len(reduced_parts) <= 12 and only:
        text = _fold_constants(text, lambda trial: accept(trial, only))
    stripped = _strip_unused(text)
    if stripped != text and only and accept(stripped, only):
        text = stripped
    full = rows_for(text, None)
    exhausted = calls["n"] > limit
    if not full:
        return src, True, keep
    if only and not _focus_ok(full, keep, only.split(",")):
        return src, True, keep
    if not only and oracle.classify(list(full)) != oracle.classify(list(keep)):
        return src, True, keep
    return text, exhausted, full


def strict_shape(src: str) -> str:
    text = re.sub(r"/\*.*?\*/", "", src, flags=re.S)
    return re.sub(r"\s+", " ", text).strip()


def coarse_shape(src: str) -> str:
    text = strict_shape(src)
    text = re.sub(r"0x[0-9a-fA-F]+", "0", text)
    text = re.sub(r"\b\d+\b", "0", text)
    return text
