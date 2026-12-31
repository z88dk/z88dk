#!/usr/bin/env python3
"""Screen generated C for target-width undefined behavior.

Host gcc sees a 32-bit int. z88dk's classic targets use a 16-bit int, so a
shift count that is legal on the host can be undefined on the target, and a
small `u` constant is a 16-bit unsigned int there. This module is the
16-bit model. Host gcc -fsanitize=undefined still runs as a second filter
for undefined behavior that does not depend on int width. It is not
sufficient on its own.

The model accepts a shift when the count is masked, when the count is a
constant below 16, or when the left operand's type is wide enough for the
count (uint32_t for 16..31, uint64_t for 32..63). It rejects a store through
one byte or one half of a union. A later read of a wider member would see
unspecified bytes (C11 6.2.6.1p7). Reads of a narrower member after a
full-width store stay allowed.
"""

from __future__ import annotations

import re

_PARTIAL = re.compile(r"pun\.(?:b|h)\s*\[[^\]]*\]\s*=(?!=)")
_HEX_U = re.compile(r"0x[0-9a-fA-F]+u(?!ll)")
_COMMENT = re.compile(r"/\*.*?\*/", re.S)
_STRING = re.compile(r'"(?:\\.|[^"\\])*"')

_WIDE32 = {
    "state",
    "acc",
    "inv",
    "tmp",
    "i",
    "g_vol",
    "pun.w",
    "rec.x",
    "rec.z",
}
_WIDE64 = {"w64", "g_w64"}


def _strip_comments(src: str) -> str:
    text = _COMMENT.sub(" ", src)
    return _STRING.sub('""', text)


def _wrapped(expr: str) -> bool:
    if not (expr.startswith("(") and expr.endswith(")")):
        return False
    depth = 0
    for index, ch in enumerate(expr):
        if ch == "(":
            depth += 1
        elif ch == ")":
            depth -= 1
            if depth == 0:
                return index == len(expr) - 1
            if depth < 0:
                return False
    return False


def _unwrap(expr: str) -> str:
    text = expr.strip()
    while _wrapped(text):
        text = text[1:-1].strip()
    return text


def _top_op(expr: str) -> tuple[str, str, str] | None:
    """Split expr at one top-level operator. The caller handles `?:`."""
    text = _unwrap(expr)
    depth = 0
    for index, ch in enumerate(text):
        if ch == "(":
            depth += 1
            continue
        if ch == ")":
            depth -= 1
            continue
        if depth != 0:
            continue
        pair = text[index : index + 2]
        if pair in ("<<", ">>", "<=", ">=", "==", "!="):
            return pair, text[:index], text[index + 2 :]
    depth = 0
    for index, ch in enumerate(text):
        if ch == "(":
            depth += 1
            continue
        if ch == ")":
            depth -= 1
            continue
        if depth != 0 or index == 0:
            continue
        if ch in "+-*/%^&|<>":
            return ch, text[:index], text[index + 1 :]
    return None


def _leading_cast(expr: str) -> tuple[str, str] | None:
    text = expr.strip()
    for name in ("uint64_t", "uint32_t", "unsigned long long", "unsigned long"):
        token = "(" + name + ")"
        if text.startswith(token):
            return name, text[len(token) :].strip()
    return None


def width_of(expr: str) -> int:
    """Return 16, 32, or 64. Zero means the model cannot see a safe width."""
    text = _unwrap(expr)
    if not text:
        return 0
    cast = _leading_cast(text)
    if cast:
        name = cast[0]
        if name in ("uint64_t", "unsigned long long"):
            return 64
        return 32
    if text in _WIDE64 or text.endswith("ull"):
        return 64
    if text in _WIDE32 or text.startswith("g_arr["):
        return 32
    match = re.fullmatch(r"0x([0-9a-fA-F]+)u", text)
    if match:
        return 32 if int(match.group(1), 16) > 0xFFFF else 16
    match = re.fullmatch(r"(\d+)u", text)
    if match:
        return 32 if int(match.group(1), 10) > 0xFFFF else 16
    depth = 0
    qmark = colon = -1
    for index, ch in enumerate(text):
        if ch == "(":
            depth += 1
        elif ch == ")":
            depth -= 1
        elif ch == "?" and depth == 0 and qmark < 0:
            qmark = index
        elif ch == ":" and depth == 0 and qmark >= 0:
            colon = index
            break
    if qmark >= 0 and colon > qmark:
        return max(width_of(text[qmark + 1 : colon]), width_of(text[colon + 1 :]))
    split = _top_op(text)
    if not split:
        return 0
    op, left, right = split
    if op in ("<<", ">>"):
        return width_of(left)
    if op in ("<=", ">=", "==", "!=", "<", ">"):
        # A relational expression has type int, which is 16 bits on z88dk.
        return 16
    return max(width_of(left), width_of(right))


def _match_back(src: str, j: int, open_ch: str, close_ch: str) -> int:
    depth = 0
    for k in range(j, -1, -1):
        if src[k] == close_ch:
            depth += 1
        elif src[k] == open_ch:
            depth -= 1
            if depth == 0:
                return k
    return 0


def _expr_before(src: str, op_at: int) -> str:
    j = op_at - 1
    while j >= 0 and src[j] in " \t\n":
        j -= 1
    if j < 0:
        return ""
    end = j
    if src[j] == ")":
        return src[_match_back(src, j, "(", ")") : end + 1]
    if src[j] == "]":
        k = j
        while k >= 0 and src[k] == "]":
            k = _match_back(src, k, "[", "]") - 1
            while k >= 0 and src[k] in " \t":
                k -= 1
        while k >= 0 and (src[k].isalnum() or src[k] in "._"):
            k -= 1
        return src[k + 1 : end + 1]
    k = j
    while k >= 0 and (src[k].isalnum() or src[k] in "._"):
        k -= 1
    return src[k + 1 : j + 1]


def _count_text(src: str, after: int) -> str:
    j = after
    n = len(src)
    while j < n and src[j] in " \t\n":
        j += 1
    if j >= n:
        return ""
    if src[j] == "(":
        depth = 0
        for k in range(j, n):
            if src[k] == "(":
                depth += 1
            elif src[k] == ")":
                depth -= 1
                if depth == 0:
                    return src[j : k + 1]
        return src[j:]
    k = j
    while k < n and (src[k].isalnum() or src[k] == "x"):
        k += 1
    return src[j:k]


def _count_limit(count: str) -> int | None:
    """Constant shift count, or None when the count is masked or not constant."""
    text = _unwrap(count)
    if re.search(r"&\s*(15|31|63)u\b", text):
        return None
    match = re.fullmatch(r"(\d+)u?", text)
    if not match:
        return None
    return int(match.group(1), 10)


def _bad_shift(src: str) -> bool:
    index = 0
    while index < len(src):
        op_at = src.find("<<", index)
        op2 = src.find(">>", index)
        if op_at < 0 and op2 < 0:
            return False
        if op_at < 0 or (op2 >= 0 and op2 < op_at):
            op_at = op2
        left = _expr_before(src, op_at)
        count = _count_text(src, op_at + 2)
        limit = _count_limit(count)
        if limit is not None and limit >= 16:
            wide = width_of(left)
            need = 64 if limit >= 32 else 32
            if wide < need:
                return True
        index = op_at + 2
    return False


def _uncast_hex(src: str) -> bool:
    for match in _HEX_U.finditer(src):
        before = src[: match.start()].rstrip()
        if before.endswith("(uint32_t)") or before.endswith("(uint64_t)"):
            continue
        return True
    return False


def target_width_screen(src: str) -> str:
    """Return ok or ub under the 16-bit int model."""
    text = _strip_comments(src)
    if _PARTIAL.search(text):
        return "ub"
    if _uncast_hex(text):
        return "ub"
    if _bad_shift(text):
        return "ub"
    return "ok"
