#!/usr/bin/env python3
"""Seeded generator of UB-free C programs for differential fuzzing.

The same seed always emits the same source. The stream is xorshift64* in this
file, so output does not follow the Python random module.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import sys
from pathlib import Path

import screen

MASK64 = (1 << 64) - 1


class Rng:
    """xorshift64*. Seed 0 is remapped so the state stays nonzero."""

    def __init__(self, seed: int) -> None:
        self.s = seed & MASK64
        if self.s == 0:
            self.s = 0x9E3779B97F4A7C15

    def next(self) -> int:
        x = self.s
        x ^= (x >> 12) & MASK64
        x ^= (x << 25) & MASK64
        x ^= (x >> 27) & MASK64
        x &= MASK64
        self.s = x
        return (x * 0x2545F4914F6CDD1D) & MASK64

    def rand(self, n: int) -> int:
        if n <= 0:
            raise ValueError(n)
        return self.next() % n

    def choice(self, seq):
        return seq[self.rand(len(seq))]

    def u32(self) -> int:
        return self.next() & 0xFFFFFFFF

    def shuffle(self, seq):
        arr = list(seq)
        for i in range(len(arr) - 1, 0, -1):
            j = self.rand(i + 1)
            arr[i], arr[j] = arr[j], arr[i]
        return arr


class Gen:
    def __init__(self, seed: int) -> None:
        self.seed = seed & MASK64
        self.rng = Rng(self.seed)
        self.depth3_left = 1
        self.u64_div_left = 1

    def k32(self) -> str:
        # A bare `u` constant that fits in 16 bits is unsigned int on z88dk.
        # The cast keeps every 32-bit literal at uint32_t width, including 0.
        return f"((uint32_t)0x{self.rng.u32():08x}u)"

    def k64(self) -> str:
        return f"0x{self.rng.next() & MASK64:016x}ull"

    def atom32(self) -> str:
        return self.rng.choice(
            [
                "state",
                "acc",
                "inv",
                "tmp",
                "i",
                "rec.x",
                "rec.z",
                "((uint32_t)rec.y)",
                "((uint32_t)rec.f0)",
                "((uint32_t)rec.f1)",
                "((uint32_t)rec.f2)",
                "pun.w",
                "((uint32_t)pun.h[0])",
                "((uint32_t)pun.h[1])",
                "((uint32_t)pun.b[0])",
                "((uint32_t)pun.b[1])",
                "((uint32_t)pun.b[2])",
                "((uint32_t)pun.b[3])",
                "g_arr[(i & 7u)]",
                "((uint32_t)w64)",
                "((uint32_t)(w64 >> 32))",
                self.k32(),
            ]
        )

    def atom64(self) -> str:
        return self.rng.choice(
            [
                "w64",
                "((uint64_t)state)",
                "((uint64_t)acc)",
                "((uint64_t)tmp)",
                "g_w64",
                self.k64(),
            ]
        )

    def expr32(self, depth: int) -> str:
        if depth <= 0 or self.rng.rand(5) == 0:
            return self.atom32()
        if depth >= 3 and self.depth3_left <= 0:
            depth = 2
        if depth >= 3:
            self.depth3_left -= 1
        kind = self.rng.rand(10)
        a = self.expr32(depth - 1)
        b = self.expr32(depth - 1)
        if kind == 0:
            return f"({a} + {b})"
        if kind == 1:
            return f"({a} - {b})"
        if kind == 2:
            return f"({a} * {b})"
        if kind == 3:
            return f"({a} ^ {b})"
        if kind == 4:
            return f"({a} & {b})"
        if kind == 5:
            return f"({a} | {b})"
        if kind == 6:
            amt = self.rng.rand(32)
            if self.rng.rand(2) == 0:
                return f"({a} << {amt}u)"
            return f"({a} << ({b} & 31u))"
        if kind == 7:
            amt = self.rng.rand(32)
            if self.rng.rand(2) == 0:
                return f"({a} >> {amt}u)"
            return f"({a} >> ({b} & 31u))"
        if kind == 8:
            return f"({a} / ({b} | 1u))"
        return f"({a} % ({b} | 1u))"

    def expr64(self, depth: int) -> str:
        if depth <= 0 or self.rng.rand(4) == 0:
            return self.atom64()
        kind = self.rng.rand(8)
        a = self.expr64(depth - 1)
        b = self.expr64(depth - 1)
        if kind == 0:
            return f"({a} + {b})"
        if kind == 1:
            return f"({a} - {b})"
        if kind == 2:
            return f"({a} ^ {b})"
        if kind == 3:
            return f"({a} & {b})"
        if kind == 4:
            return f"({a} | {b})"
        if kind == 5:
            sh = self.rng.rand(64)
            return f"({a} << {sh}u)"
        if kind == 6:
            return f"({a} >> ({self.expr32(1)} & 63u))"
        if self.u64_div_left <= 0:
            return f"({a} ^ {b})"
        self.u64_div_left -= 1
        return f"({a} / ({b} | 1ull))"

    def ternary(self) -> str:
        c1 = self.expr32(1)
        c2 = self.expr32(1)
        a = self.expr32(1)
        b = self.expr32(1)
        d = self.expr32(1)
        rel = self.rng.choice(["<", ">", "<=", ">=", "==", "!="])
        rel2 = self.rng.choice(["<", ">"])
        return (
            f"state = (({c1} {rel} {c2}) ? {a} : "
            f"((({self.expr32(0)} {rel2} {self.k32()})) ? {b} : {d}));\n"
        )

    def switch_block(self) -> str:
        width = 2 + self.rng.rand(3)
        start = self.rng.rand(8 - width)
        covered = set(range(start, start + width))
        fall = None
        for i in range(7):
            if i not in covered and (i + 1) not in covered:
                fall = i
                break
        if fall is None:
            covered = {0, 1}
            fall = 3
        fall_set = {fall, fall + 1}
        singles = [n for n in range(8) if n not in covered and n not in fall_set]
        if len(singles) > 2:
            singles = self.rng.shuffle(singles)[: 1 + self.rng.rand(2)]

        def stmt() -> str:
            return f"    state = {self.expr32(2)};\n"

        blocks = []
        range_lines = [f"case {n}u:\n" for n in range(start, start + width)]
        range_lines.append(stmt())
        range_lines.append("    break;\n")
        blocks.append("".join(range_lines))

        fall_lines = [
            f"case {fall}u:\n",
            stmt(),
            "    /* fall through */\n",
            f"case {fall + 1}u:\n",
            stmt(),
            "    break;\n",
        ]
        blocks.append("".join(fall_lines))
        for n in singles:
            blocks.append(f"case {n}u:\n{stmt()}    break;\n")
        blocks = self.rng.shuffle(blocks)
        out = ["switch (state & 7u) {\n"]
        for block in blocks:
            for line in block.splitlines(keepends=True):
                out.append("    " + line if line.strip() else line)
        out.append("default:\n")
        out.append(f"    state = {self.expr32(1)};\n")
        out.append("    break;\n")
        out.append("}\n")
        return "".join(out)

    def loop_mul(self) -> str:
        trip = 3 + self.rng.rand(6)
        return (
            f"for (i = 0u; i < {trip}u; i = i + 1u) {{\n"
            "    acc = (acc + (i * inv));\n"
            "}\n"
            "state = (state ^ acc);\n"
        )

    def loop_add(self) -> str:
        trip = 3 + self.rng.rand(6)
        return (
            f"for (i = 0u; i < {trip}u; i = i + 1u) {{\n"
            "    acc = (acc + inv);\n"
            "}\n"
            "state = (state + acc);\n"
        )

    def volatile_stmt(self) -> str:
        k = self.k32()
        return (
            "tmp = g_vol;\n"
            f"g_vol = (state ^ {k});\n"
            "state = (state + tmp);\n"
            "tmp = g_vol;\n"
            "state = (state ^ tmp);\n"
        )

    def memcpy_stmt(self) -> str:
        return (
            "{\n"
            "    uint32_t slot;\n"
            "    uint32_t *pa;\n"
            "    uint32_t *pb;\n"
            "    slot = state;\n"
            "    pa = &slot;\n"
            "    pb = pa;\n"
            f"    *pb = ((*pa + {self.k32()}) ^ tmp);\n"
            "    state = (state ^ *pa);\n"
            "    memcpy(&tmp, pa, sizeof tmp);\n"
            "    state = (state ^ tmp);\n"
            "}\n"
        )

    def union_stmt(self) -> str:
        # Stores are full-width. Narrower members are read only after that
        # store, so no byte is left unspecified. A one-byte store followed
        # by a read of pun.w is not portable C.
        return (
            "{\n"
            "    uint32_t *wp;\n"
            "    uint32_t word;\n"
            "    wp = &pun.w;\n"
            f"    *wp = (state ^ {self.expr32(1)});\n"
            "    word = pun.w;\n"
            "    word = (word ^ ((uint32_t)pun.h[0]) ^ "
            "(((uint32_t)pun.h[1]) << 16));\n"
            "    word = (word ^ ((uint32_t)pun.b[0]) ^ ((uint32_t)pun.b[1]) ^ "
            "((uint32_t)pun.b[2]) ^ ((uint32_t)pun.b[3]));\n"
            "    *wp = word;\n"
            "    state = pun.w;\n"
            "}\n"
        )

    def bitfield_stmt(self) -> str:
        return (
            f"rec.f0 = ((unsigned)(state & 7u));\n"
            f"rec.f1 = ((unsigned)((state >> 3) & 31u));\n"
            f"rec.f2 = ((unsigned)((state >> 8) & 15u));\n"
            "rec.y = ((uint16_t)state);\n"
            f"rec.x = (rec.x ^ {self.expr32(1)});\n"
            "rec.z = (rec.x + ((uint32_t)rec.f0) + ((uint32_t)rec.f1) + "
            "((uint32_t)rec.f2) + ((uint32_t)rec.y));\n"
            "state = (state ^ rec.z ^ rec.x);\n"
        )

    def call_stmt(self) -> str:
        return (
            f"state = ft[(state & 3u)]({self.expr32(1)});\n"
        )

    def array_stmt(self) -> str:
        return (
            f"g_arr[(i & 7u)] = ({self.expr32(1)});\n"
            "state = (state ^ g_arr[(i & 7u)] ^ g_arr[((i + 1u) & 7u)]);\n"
        )

    def wide_stmt(self) -> str:
        return f"w64 = {self.expr64(2)};\nstate = (state ^ ((uint32_t)w64) ^ ((uint32_t)(w64 >> 32)));\n"

    def masked_stmt(self) -> str:
        return f"state = {self.expr32(3)};\n"

    def extra(self) -> str:
        kind = self.rng.rand(8)
        if kind == 0:
            return self.volatile_stmt()
        if kind == 1:
            return self.memcpy_stmt()
        if kind == 2:
            return self.union_stmt()
        if kind == 3:
            return self.bitfield_stmt()
        if kind == 4:
            return self.call_stmt()
        if kind == 5:
            return self.array_stmt()
        if kind == 6:
            return self.wide_stmt()
        return self.ternary()

    def helper(self, name: str) -> str:
        saved = self.depth3_left
        self.depth3_left = 0
        body = self._helper_expr(2)
        self.depth3_left = saved
        return f"static uint32_t {name}(uint32_t x) {{\n    return {body};\n}}\n"

    def _helper_expr(self, depth: int) -> str:
        if depth <= 0 or self.rng.rand(3) == 0:
            if self.rng.rand(2) == 0:
                return "x"
            return self.k32()
        kind = self.rng.rand(6)
        a = self._helper_expr(depth - 1)
        b = self._helper_expr(depth - 1)
        ops = ["+", "^", "&", "|", "<<", ">>"]
        op = ops[kind]
        if op == "<<":
            return f"({a} << {self.rng.rand(16)}u)"
        if op == ">>":
            return f"({a} >> {self.rng.rand(16)}u)"
        return f"({a} {op} {b})"

    def emit(self) -> str:
        g_vol = self.k32()
        g_w = self.k64()
        arr = ", ".join(self.k32() for _ in range(8))
        state0 = f"((uint32_t)0x{self.seed & 0xFFFFFFFF:08x}u)"
        helpers = "\n".join(self.helper(f"op{n}") for n in range(4))
        chunks = [
            self.masked_stmt(),
            self.wide_stmt(),
            self.union_stmt(),
            self.memcpy_stmt(),
            self.volatile_stmt(),
            "inv = (state | 1u);\n",
            "acc = 0u;\n",
            self.loop_mul(),
            "acc = 0u;\n",
            self.loop_add(),
            self.switch_block(),
            self.ternary(),
            self.call_stmt(),
            self.bitfield_stmt(),
            self.array_stmt(),
        ]
        for _ in range(4 + self.rng.rand(7)):
            chunks.append(self.extra())
        regions: list[str] = []
        for chunk in chunks:
            regions.extend(explode(chunk))
        # The checksum fold is deletable too, so a minimizer can keep one line.
        regions.extend(
            [
                "state = (state ^ acc ^ inv ^ tmp ^ i);\n",
                "state = (state ^ rec.x ^ rec.z ^ ((uint32_t)rec.y));\n",
                "state = (state ^ ((uint32_t)rec.f0) ^ ((uint32_t)rec.f1) ^ ((uint32_t)rec.f2));\n",
                "state = (state ^ pun.w ^ ((uint32_t)pun.h[0]) ^ ((uint32_t)pun.b[3]));\n",
                "state = (state ^ ((uint32_t)w64) ^ ((uint32_t)(w64 >> 32)));\n",
                "tmp = g_vol;\n",
                "state = (state ^ tmp);\n",
                "state = (state ^ g_arr[0] ^ g_arr[1] ^ g_arr[2] ^ g_arr[3]);\n",
                "state = (state ^ g_arr[4] ^ g_arr[5] ^ g_arr[6] ^ g_arr[7]);\n",
            ]
        )
        body = "".join("/*R*/\n" + r for r in regions)
        return f"""/* seed: {self.seed} */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static volatile uint32_t g_vol = {g_vol};
static uint32_t g_arr[8] = {{ {arr} }};
static uint64_t g_w64 = {g_w};

struct Rec {{
    uint32_t x;
    unsigned f0 : 3;
    unsigned f1 : 5;
    unsigned f2 : 4;
    uint16_t y;
    uint32_t z;
}};

union Pun {{
    uint32_t w;
    uint16_t h[2];
    uint8_t b[4];
}};

{helpers}
static uint32_t (*const ft[4])(uint32_t) = {{ op0, op1, op2, op3 }};

int main(void) {{
    uint32_t state;
    uint32_t acc;
    uint32_t inv;
    uint32_t tmp;
    uint32_t i;
    struct Rec rec;
    union Pun pun;
    uint64_t w64;

    state = {state0};
    acc = 0u;
    inv = 1u;
    tmp = 0u;
    i = 0u;
    rec.x = 0u;
    rec.f0 = 0u;
    rec.f1 = 0u;
    rec.f2 = 0u;
    rec.y = 0u;
    rec.z = 0u;
    pun.w = 0u;
    w64 = g_w64;
/* BEGIN-REGIONS */
{body}/* END-REGIONS */
    printf("%08lx\\n", (unsigned long)state);
    return 0;
}}
"""


def explode(text: str) -> list[str]:
    """Split a straight-line chunk into one region per statement.

    A brace group stays in one region so a loop or a switch is not torn apart.
    """
    if "{" in text:
        if not text.endswith("\n"):
            text += "\n"
        return [text]
    lines = []
    for line in text.splitlines():
        if line.strip():
            lines.append(line + "\n")
    return lines


def paren_balance(src: str) -> bool:
    depth = 0
    i = 0
    n = len(src)
    while i < n:
        if src.startswith("/*", i):
            j = src.find("*/", i + 2)
            if j < 0:
                return False
            i = j + 2
            continue
        ch = src[i]
        if ch == '"':
            i += 1
            while i < n and src[i] != '"':
                if src[i] == "\\":
                    i += 2
                    continue
                i += 1
            i += 1
            continue
        if ch == "(":
            depth += 1
        elif ch == ")":
            depth -= 1
            if depth < 0:
                return False
        i += 1
    return depth == 0


def generate(seed: int) -> str:
    return Gen(seed).emit()


def sha256_text(text: str) -> str:
    return hashlib.sha256(text.encode("utf-8")).hexdigest()


def split_regions(src: str) -> tuple[str, list[str], str]:
    begin = "/* BEGIN-REGIONS */\n"
    end = "/* END-REGIONS */\n"
    b = src.index(begin)
    e = src.index(end)
    prefix = src[: b + len(begin)]
    suffix = src[e:]
    body = src[b + len(begin) : e]
    parts: list[str] = []
    for chunk in body.split("/*R*/\n"):
        if chunk.strip():
            if not chunk.endswith("\n"):
                chunk += "\n"
            parts.append(chunk)
    return prefix, parts, suffix


def join_regions(prefix: str, parts: list[str], suffix: str) -> str:
    body = "".join("/*R*/\n" + p for p in parts)
    return prefix + body + suffix


def verify_ledger(path: Path) -> int:
    data = json.loads(path.read_text(encoding="utf-8"))
    bad = 0
    seen = []
    for issue in data.get("issues", []):
        raw_seeds = [issue["seed"]]
        for extra in issue.get("also_seeds", []):
            raw_seeds.append(extra["seed"] if isinstance(extra, dict) else extra)
        for seed in raw_seeds:
            seed = int(seed)
            seen.append(seed)
            text = generate(seed)
            if seed == int(issue["seed"]):
                got = sha256_text(text)
                want = issue.get("origin_sha256", "")
                if want and got != want:
                    print(f"mismatch seed {seed} for {issue['id']}", file=sys.stderr)
                    bad += 1
            again = generate(int(seed))
            if again != text:
                print(f"unstable seed {seed}", file=sys.stderr)
                bad += 1
    if not seen and not data.get("issues"):
        text = generate(1)
        if generate(1) != text:
            print("unstable seed 1", file=sys.stderr)
            bad += 1
    if bad:
        print(f"verify failed: {bad}", file=sys.stderr)
        return 1
    print(f"verify ok: {len(seen)} ledger seeds")
    return 0


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description="Emit one UB-free C program for a seed.")
    ap.add_argument("--seed", type=int, default=0)
    ap.add_argument("-o", "--output", type=Path)
    ap.add_argument("--check", action="store_true", help="generate twice and compare")
    ap.add_argument("--verify-ledger", type=Path, help="regenerate ledger seeds and check hashes")
    ap.add_argument("--self-test", action="store_true")
    args = ap.parse_args(argv)
    if args.verify_ledger:
        return verify_ledger(args.verify_ledger)
    if args.self_test:
        for seed in (0, 1, 17, 250, 2**32 - 1):
            a = generate(seed)
            b = generate(seed)
            if a != b:
                print(f"unstable {seed}", file=sys.stderr)
                return 1
            prefix, parts, suffix = split_regions(a)
            if join_regions(prefix, parts, suffix) != a:
                print(f"region round-trip failed {seed}", file=sys.stderr)
                return 1
            if 'printf("%08lx\\n"' not in a:
                print(f"missing checksum print {seed}", file=sys.stderr)
                return 1
            if not paren_balance(a):
                print(f"unbalanced parens {seed}", file=sys.stderr)
                return 1
            if screen.target_width_screen(a) != "ok":
                print(f"target-width screen failed {seed}", file=sys.stderr)
                return 1
        print("self-test ok")
        return 0
    text = generate(args.seed)
    if args.check and generate(args.seed) != text:
        print("unstable", file=sys.stderr)
        return 1
    if args.output:
        args.output.write_text(text, encoding="utf-8")
    else:
        sys.stdout.write(text)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
