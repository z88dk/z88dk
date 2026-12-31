#!/usr/bin/env python3
"""Group a minimized disagreement by who is wrong and which feature remains.

The key is not the minimized source. Two programs that fail the same config
set against the host, with the same symptom and the same primary feature,
are one root-cause group. Setup that differs across seeds does not open a
new group.

`primary` is the highest-priority construct still in the minimized region.
A comparison with a high-bit constant outranks a leftover shift. This can
merge two bugs that share a config set and a primary feature. It does not
treat every minimized program as its own bug.
"""

from __future__ import annotations

import re

_COMMENT = re.compile(r"/\*.*?\*/", re.S)
# A shift's '<' or '>' is not a comparison. Match the two-character
# operators first, then a bracket that is not part of '<<' or '>>'.
_REL = re.compile(r"(<=|>=|==|!=|(?<![<])<(?![<])|(?<![>])>(?![>]))")
_HEX = re.compile(r"0x([0-9a-fA-F]+)")

# Compiler plus CPU. Opt-level rows of one compiler on Z80 share a role.
_ROLES = (
    ("sccz80-z80", lambda name: name.startswith("sccz80") and "8080" not in name and "8085" not in name),
    ("sccz80-8080", lambda name: name.startswith("sccz80") and "8080" in name),
    ("sccz80-8085", lambda name: name.startswith("sccz80") and "8085" in name),
    ("80cc-z80", lambda name: name.startswith("80cc") and "8080" not in name and "8085" not in name),
    ("80cc-8080", lambda name: "80cc" in name and "8080" in name),
    ("80cc-8085", lambda name: "80cc" in name and "8085" in name),
)

_PRIMARY = (
    "hibit-rel",
    "rel",
    "shift",
    "div",
    "mul",
    "call",
    "switch",
    "bitfield",
    "union",
    "wide",
    "memcpy",
    "volatile",
    "loop",
    "bitwise",
    "other",
)


def _region(src: str) -> str:
    begin = src.find("/* BEGIN-REGIONS */")
    end = src.find("/* END-REGIONS */")
    if begin >= 0 and end > begin:
        body = src[begin:end]
    else:
        body = src
    return _COMMENT.sub(" ", body)


def features_of(src: str) -> tuple[str, ...]:
    body = _region(src)
    found = []
    if _REL.search(body):
        found.append("rel")
    if "<<" in body or ">>" in body:
        found.append("shift")
    if re.search(r"(?<![\w])/(?![\*/])|%", body):
        found.append("div")
    if re.search(r"(?<![/\w])\*(?![/\w])", body):
        found.append("mul")
    if "ft[" in body:
        found.append("call")
    if "switch" in body:
        found.append("switch")
    if re.search(r"rec\.f[012]", body):
        found.append("bitfield")
    if "pun." in body:
        found.append("union")
    if "uint64_t" in body or "w64" in body or "ull" in body:
        found.append("wide")
    if "memcpy" in body:
        found.append("memcpy")
    if "g_vol" in body:
        found.append("volatile")
    if re.search(r"\bfor\b", body):
        found.append("loop")
    if re.search(r"\^|&|\|", body):
        found.append("bitwise")
    hibit = False
    for match in _HEX.finditer(body):
        if int(match.group(1), 16) >= 0x80000000:
            hibit = True
            break
    if hibit and "rel" in found:
        found.append("hibit-rel")
    return tuple(found)


def primary_of(feats: tuple[str, ...] | set[str]) -> str:
    have = set(feats)
    for name in _PRIMARY:
        if name in have:
            return name
    return "other"


def role_of(name: str) -> str:
    for role, pred in _ROLES:
        if pred(name):
            return role
    return name


def wrong_roles(rows: list[tuple[str, str]], host: str) -> tuple[str, ...]:
    """Roles whose checksum does not match the host.

    A role whose opt-level rows disagree with each other is marked split.
    """
    grouped: dict[str, list[str]] = {}
    for name, token in rows:
        grouped.setdefault(role_of(name), []).append(token)
    wrong = []
    for role, _pred in _ROLES:
        tokens = grouped.get(role)
        if not tokens:
            continue
        matches = [token == host for token in tokens]
        if all(matches):
            continue
        if any(matches):
            wrong.append(role + ":split")
        else:
            wrong.append(role)
    for role, tokens in grouped.items():
        if any(role == known for known, _pred in _ROLES):
            continue
        if any(token != host for token in tokens):
            wrong.append(role)
    return tuple(wrong)


def symptom_of(rows: list[tuple[str, str]]) -> str:
    tokens = [token for _name, token in rows]
    if any(token == "CRASH" for token in tokens):
        return "crash"
    if any(token == "TIMEOUT" for token in tokens):
        return "hang"
    return "value"


def group_key(src: str, rows: list[tuple[str, str]], host: str) -> str:
    pair = ",".join(wrong_roles(rows, host)) or "none"
    feats = features_of(src)
    return f"{pair}|{symptom_of(rows)}|{primary_of(feats)}"
