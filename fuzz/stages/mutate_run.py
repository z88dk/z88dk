#!/usr/bin/env python3
"""Mutation and stage-boundary fuzzer for the z88dk sccz80 pipeline.

Owns fuzz/stages only. Does not edit compiler sources.
"""

import hashlib
import json
import os
import re
import shutil
import signal
import subprocess
import sys
import tempfile
import time
from concurrent.futures import ProcessPoolExecutor, as_completed
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
HERE = Path(__file__).resolve().parent
BIN = HERE / "build-asan" / "bin"
ZCC = BIN / "zcc"
ZCCCFG = ROOT / "lib" / "config"
LIB = ROOT / "lib"
CORPUS = HERE / "corpus"
CRASHES = HERE / "crashes"
REPRO = HERE / "reproducers"
STATE = HERE / "state"
LOGS = HERE / "logs"
def _state_file(env_key, name):
    """Status and inbox paths. An env override wins; otherwise a local name."""
    override = os.environ.get(env_key)
    if override:
        return Path(override)
    return HERE / name


STATUS = _state_file("FM_STAGES_STATUS", "z88dk-fuzz-stages.status")
INBOX = _state_file("FM_STAGES_INBOX", "z88dk-fuzz-stages.inbox")

SEED_CAP = 8192
INPUT_CAP = 64 * 1024
TIMEOUT = 10
WORKERS = 3
RAW_CAP = 4
RNG_BASE = 20261230
TARGET_PIPELINE = 3500
TARGET_STAGE = 1500

CPUS = ["z80", "z180", "z80n", "gbz80", "8080", "8085"]
CPU_RULES = {
    "z80": LIB / "arch" / "z80" / "z80_rules.1",
    "z180": LIB / "arch" / "z180" / "z180_rules.1",
    "z80n": LIB / "arch" / "z80n" / "z80n_rules.1",
    "gbz80": LIB / "arch" / "gbz80" / "gbz80_rules.1",
    "8080": LIB / "arch" / "8080" / "8080_rules.1",
    "8085": LIB / "arch" / "8085" / "8085_rules.1",
}
INTRINSIC = LIB / "z88dk_intrinsic"
RULES = {
    1: LIB / "sccz80_rules.1",
    2: LIB / "sccz80_rules.2",
    3: LIB / "sccz80_rules.3",
}

ASAN_OPTIONS = "abort_on_error=1:halt_on_error=1:detect_leaks=0:symbolize=1"
UBSAN_OPTIONS = "halt_on_error=0:print_stacktrace=1:symbolize=1"

OP_SWAP = {
    "==": "!=", "!=": "==", "<=": "<", "<": "<=", ">=": ">", ">": ">=",
    "&&": "||", "||": "&&", "<<": ">>", ">>": "<<",
    "+": "-", "-": "+", "*": "/", "/": "*", "%": "*",
    "&": "|", "|": "&", "^": "&",
}
OP_RE = re.compile(r"==|!=|<=|>=|&&|\|\||<<|>>|\+\+|--|->|[+\-*/%<>&|^]")
NUM_RE = re.compile(r"\b(?:0x[0-9A-Fa-f]+|\d+)\b")
TYPE_RE = re.compile(
    r"\b(?:unsigned\s+char|unsigned\s+short|unsigned\s+int|unsigned\s+long|"
    r"signed\s+char|signed\s+short|signed\s+int|char|short|int|long)\b"
)
TYPE_FLIP = {
    "int": "unsigned int",
    "unsigned int": "int",
    "char": "unsigned char",
    "unsigned char": "char",
    "short": "int",
    "unsigned short": "short",
    "long": "int",
    "unsigned long": "long",
    "signed int": "unsigned int",
    "signed char": "char",
    "signed short": "unsigned short",
}
ASM_OP_RE = re.compile(
    r"^(\s+)(ld|inc|dec|add|sub|adc|sbc|and|or|xor|cp|jp|jr|call|ret|push|pop|"
    r"djnz|ex|bit|set|res|nop|halt|di|ei)\b(.*)$",
    re.I,
)
ASM_SWAP = {"inc": "dec", "dec": "inc", "add": "sub", "sub": "add",
            "jp": "jr", "jr": "jp", "call": "jp"}
LABEL_RE = re.compile(r"^([.A-Za-z_][\w]*):")
FRAME_RE = re.compile(r"^\s*#\d+\s+0x[0-9a-fA-F]+\s+in\s+(\S+)")
SAN_MARK = re.compile(
    r"(ERROR:\s*AddressSanitizer:\s*\S+|runtime error:\s*.+|SUMMARY:\s*AddressSanitizer:\s*\S+)"
)


def commit_hash():
    out = subprocess.check_output(
        ["git", "-C", str(ROOT), "rev-parse", "HEAD"], text=True
    ).strip()
    return out


def provenance():
    return (
        "asan+ubsan build in fuzz/stages/build-asan/bin "
        "(separate from fuzz/foundations/build-asan), "
        "commit %s, gcc, "
        "-fsanitize=address,undefined -fno-omit-frame-pointer -g -O1. "
        "Campaign z88dk-sccz80 adds -fno-sanitize-address-use-after-scope. "
        "Campaign z88dk-z80asm adds -fno-sanitize=alignment. "
        "build-asan.sh also writes z88dk-sccz80.scope and z88dk-z80asm.align "
        "with those checks left on. UBSAN prints and continues. ASAN aborts. "
        "detect_leaks=0. Stored commands expand $Z88DK_ROOT and "
        "${TMPDIR:-/tmp}."
        % commit_hash()
    )


def campaign_env():
    env = os.environ.copy()
    env["ZCCCFG"] = str(ZCCCFG)
    env["Z88DK_ROOT"] = str(ROOT)
    env["PATH"] = str(BIN) + os.pathsep + env.get("PATH", "")
    env["ASAN_OPTIONS"] = ASAN_OPTIONS
    env["UBSAN_OPTIONS"] = UBSAN_OPTIONS
    env["LSAN_OPTIONS"] = "detect_leaks=0"
    return env


def limits():
    try:
        import resource
        resource.setrlimit(resource.RLIMIT_CPU, (20, 20))
        resource.setrlimit(resource.RLIMIT_FSIZE, (8 * 1024 * 1024, 8 * 1024 * 1024))
    except (ImportError, ValueError, OSError):
        pass


def run_argv(argv, cwd, env, timeout=TIMEOUT, stdin_bytes=None):
    """Run argv. Return (class_hint, returncode, combined_text).

    class_hint is 'hang' on timeout, else None (caller classifies).
    """
    proc = subprocess.Popen(
        argv,
        cwd=cwd,
        env=env,
        stdin=subprocess.PIPE if stdin_bytes is not None else subprocess.DEVNULL,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        start_new_session=True,
        preexec_fn=limits,
    )
    try:
        out, err = proc.communicate(stdin_bytes, timeout=timeout)
    except subprocess.TimeoutExpired:
        try:
            os.killpg(proc.pid, signal.SIGKILL)
        except OSError:
            proc.kill()
        out, err = proc.communicate()
        text = (out + b"\n" + err).decode("utf-8", "replace")
        return "hang", None, text
    text = (out + b"\n" + err).decode("utf-8", "replace")
    return None, proc.returncode, text


def shell_join(argv):
    import shlex
    return " ".join(shlex.quote(str(a)) for a in argv)


def relativize_shell(cmd):
    """Stored commands expand $Z88DK_ROOT and $TMPDIR. No host prefix."""
    root = str(ROOT)
    cmd = cmd.replace(root + "/", "$Z88DK_ROOT/")
    if cmd.endswith(root):
        cmd = cmd[: -len(root)] + "$Z88DK_ROOT"
    cmd = cmd.replace(root, "$Z88DK_ROOT")
    tmp = str(Path(tempfile.gettempdir()))
    for name in (
        "fm-stages-scope-zcc-opt.def",
        "fm-stages-repro.bin",
        "fm-stages-repro.o",
    ):
        cmd = cmd.replace(tmp + "/" + name, "${TMPDIR:-/tmp}/" + name)
        cmd = cmd.replace("/tmp/" + name, "${TMPDIR:-/tmp}/" + name)
    return cmd


def strip_host_paths(text):
    """Drop the checkout prefix from a sanitizer log before it is stored."""
    root = str(ROOT)
    return text.replace(root + "/", "").replace(root, ".")


def norm_space(s):
    s = re.sub(r"0x[0-9a-fA-F]+", "0x", s)
    s = re.sub(r"\s+", " ", s).strip()
    return s[:200]


def extract_sigs(text):
    """Return stable signature strings, one per sanitizer report."""
    lines = text.splitlines()
    sigs = []
    i = 0
    while i < len(lines):
        line = lines[i]
        kind = None
        if "AddressSanitizer:" in line and ("ERROR:" in line or "SUMMARY:" in line):
            msg = line.split("AddressSanitizer:", 1)[1].strip()
            msg = msg.split()[0] if msg else "asan"
            kind = "asan:" + norm_space(msg)
        elif "runtime error:" in line:
            msg = line.split("runtime error:", 1)[1]
            msg = re.sub(r"0x[0-9a-fA-F]+", "0x", msg)
            msg = re.sub(r"\s+", " ", msg).strip()
            kind = "ubsan:" + msg[:160]
        if kind:
            frames = []
            for j in range(i, min(i + 12, len(lines))):
                m = FRAME_RE.match(lines[j])
                if m:
                    frames.append(m.group(1).split("(")[0])
                if len(frames) == 3:
                    break
            sig = kind + "|" + ">".join(frames)
            if sig not in sigs:
                sigs.append(sig)
        i += 1
    return sigs


def tool_of(sig, text):
    blob = (sig + "\n" + text).lower()
    for name, label in (
        ("z88dk-sccz80", "sccz80"),
        ("sccz80", "sccz80"),
        ("z88dk-copt", "copt"),
        ("z88dk-z80asm", "z80asm"),
        ("z88dk-ucpp", "ucpp"),
        ("z88dk-zpragma", "zpragma"),
        ("codearea.c", "z80asm"),
        ("declparse.c", "sccz80"),
    ):
        if name in blob:
            return label
    if "/zcc" in blob or " zcc " in blob:
        return "zcc"
    return "pipeline"


def load_state():
    path = STATE / "progress.json"
    if path.exists():
        return json.loads(path.read_text())
    return {
        "pipeline_tested": 0,
        "stage_tested": 0,
        "clean": 0,
        "reject": 0,
        "asm_or_link": 0,
        "crash_events": 0,
        "hang_events": 0,
        "minimized": 0,
        "baseline": [],
        "next_id": 1,
        "issues": {},
    }


def save_state(st):
    STATE.mkdir(parents=True, exist_ok=True)
    (STATE / "progress.json").write_text(json.dumps(st, indent=2, sort_keys=True) + "\n")


def baseline_set(st):
    return set(st.get("baseline") or [])


def new_sigs(sigs, base):
    return [s for s in sigs if s not in base]


def classify(hint, rc, text, mode, base):
    if hint == "hang":
        return "hang", []
    sigs = extract_sigs(text)
    fresh = new_sigs(sigs, base)
    if fresh or (rc is not None and rc < 0 and not sigs):
        return "crash", fresh or ["signal:%s" % rc]
    if rc == 0:
        return "clean", sigs
    low = text.lower()
    if mode == "stage":
        return "asm_or_link", sigs
    if ("error at " in low or "undefined symbol" in low or "cannot open" in low
            or "file not found" in low or "symbol not defined" in low):
        return "asm_or_link", sigs
    return "reject", sigs


# --- mutations --------------------------------------------------------------

def _mask_strings(text):
    """Replace string and comment contents with spaces, keep length."""
    out = list(text)
    i = 0
    n = len(text)
    while i < n:
        c = text[i]
        if c == "/" and i + 1 < n and text[i + 1] == "/":
            i += 2
            while i < n and text[i] != "\n":
                out[i] = " "
                i += 1
            continue
        if c == "/" and i + 1 < n and text[i + 1] == "*":
            out[i] = out[i + 1] = " "
            i += 2
            while i + 1 < n and not (text[i] == "*" and text[i + 1] == "/"):
                if text[i] != "\n":
                    out[i] = " "
                i += 1
            if i + 1 < n:
                out[i] = out[i + 1] = " "
                i += 2
            continue
        if c == '"':
            out[i] = " "
            i += 1
            while i < n and text[i] != '"':
                if text[i] == "\\" and i + 1 < n:
                    out[i] = " "
                    out[i + 1] = " "
                    i += 2
                    continue
                if text[i] != "\n":
                    out[i] = " "
                i += 1
            if i < n:
                out[i] = " "
                i += 1
            continue
        if c == "'":
            out[i] = " "
            i += 1
            while i < n and text[i] != "'":
                if text[i] != "\n":
                    out[i] = " "
                i += 1
            if i < n:
                out[i] = " "
                i += 1
            continue
        i += 1
    return "".join(out)


def _apply_span(text, start, end, repl):
    return text[:start] + repl + text[end:]


def mut_operator(text, rng, masked):
    spans = []
    for m in OP_RE.finditer(masked):
        op = m.group(0)
        if op in OP_SWAP:
            spans.append((m.start(), m.end(), OP_SWAP[op]))
    if not spans:
        return None
    a, b, repl = rng.choice(spans)
    return _apply_span(text, a, b, repl)


def mut_constant(text, rng, masked):
    spans = []
    for m in NUM_RE.finditer(masked):
        spans.append((m.start(), m.end(), m.group(0)))
    if not spans:
        return None
    a, b, lex = rng.choice(spans)
    if lex.lower().startswith("0x"):
        try:
            val = int(lex, 16)
        except ValueError:
            return None
        val = rng.choice([0, 1, val + 1, val - 1, val * 2, 0xFF, 0xFFFF])
        repl = hex(val & 0xFFFFFFFF)
    else:
        try:
            val = int(lex)
        except ValueError:
            return None
        val = rng.choice([0, 1, -1, val + 1, val - 1, val * 2, 255, 32768, 65535])
        repl = str(val)
    return _apply_span(text, a, b, repl)


def mut_type(text, rng, masked):
    spans = []
    for m in TYPE_RE.finditer(masked):
        word = re.sub(r"\s+", " ", m.group(0))
        if word in TYPE_FLIP:
            spans.append((m.start(), m.end(), TYPE_FLIP[word]))
    if not spans:
        return None
    a, b, repl = rng.choice(spans)
    return _apply_span(text, a, b, repl)


def mut_statement(text, rng, delete):
    lines = text.splitlines(keepends=True)
    idxs = []
    for i, line in enumerate(lines):
        s = line.strip()
        if not s or s.startswith("#") or s.startswith("//") or s.startswith("/*"):
            continue
        if s.endswith(";") or s.endswith(";}"):
            idxs.append(i)
    if not idxs:
        return None
    i = rng.choice(idxs)
    if delete:
        del lines[i]
    else:
        lines.insert(i, lines[i])
    return "".join(lines)


def mut_brace(text, rng):
    positions = [i for i, c in enumerate(text) if c in "{}()[]"]
    if not positions:
        return None
    i = rng.choice(positions)
    if rng.random() < 0.5:
        return text[:i] + text[i + 1:]
    return text[:i] + text[i] + text[i:]


def mutate_c(text, rng):
    masked = _mask_strings(text)
    ops = ["op", "num", "type", "dup", "del", "brace"]
    weights = [30, 25, 15, 12, 10, 8]
    k = rng.choice([1, 1, 2, 2, 3])
    # Controlled brace damage: most cases skip it; 8% force one.
    if rng.random() < 0.08:
        k = max(k, 1)
        forced = "brace"
    else:
        forced = None
    out = text
    for n in range(k):
        kind = forced if (forced and n == 0) else rng.choices(ops, weights)[0]
        masked = _mask_strings(out)
        nxt = None
        if kind == "op":
            nxt = mut_operator(out, rng, masked)
        elif kind == "num":
            nxt = mut_constant(out, rng, masked)
        elif kind == "type":
            nxt = mut_type(out, rng, masked)
        elif kind == "dup":
            nxt = mut_statement(out, rng, delete=False)
        elif kind == "del":
            nxt = mut_statement(out, rng, delete=True)
        else:
            nxt = mut_brace(out, rng)
        if nxt is not None and len(nxt.encode("utf-8", "replace")) <= INPUT_CAP:
            out = nxt
    return out


def mutate_asm(text, rng):
    lines = text.splitlines(keepends=True)
    if not lines:
        return text

    def nl(s):
        return s if s.endswith("\n") else s + "\n"

    ops = [i for i, line in enumerate(lines) if ASM_OP_RE.match(line)]
    labels = []
    for line in lines:
        m = LABEL_RE.match(line.strip())
        if m:
            labels.append(m.group(1))
    action = rng.choice(["del", "dup", "swap", "jump", "label"])
    if action == "del" and ops:
        del lines[rng.choice(ops)]
    elif action == "dup" and ops:
        i = rng.choice(ops)
        lines.insert(i, lines[i])
    elif action == "swap" and ops:
        i = rng.choice(ops)
        m = ASM_OP_RE.match(lines[i])
        if m:
            op = m.group(2)
            low = op.lower()
            if low in ASM_SWAP:
                repl = ASM_SWAP[low]
                if op.isupper():
                    repl = repl.upper()
                lines[i] = m.group(1) + repl + m.group(3)
                if not lines[i].endswith("\n"):
                    lines[i] += "\n"
    elif action == "jump":
        jump_idx = [i for i, line in enumerate(lines)
                    if re.search(r"\b(jp|jr|call|djnz)\b", line, re.I)]
        if jump_idx:
            i = rng.choice(jump_idx)
            tgt = rng.choice(labels) if labels and rng.random() < 0.5 else "i.missing"
            lines[i] = re.sub(
                r"(\b(?:jp|jr|call|djnz)\b\s+(?:nz|z|nc|c|po|pe|p|m|nz,|z,)?\s*)([.A-Za-z_][\w]*)",
                lambda m, t=tgt: m.group(1) + t,
                lines[i],
                count=1,
                flags=re.I,
            )
    elif action == "label":
        lab_idx = [i for i, line in enumerate(lines) if LABEL_RE.match(line.strip())]
        if lab_idx:
            del lines[rng.choice(lab_idx)]
    out = "".join(lines)
    if len(out.encode("utf-8", "replace")) > INPUT_CAP:
        return text
    return out


# --- corpus -----------------------------------------------------------------

SKIP_PARTS = {
    "sdcc-build", "sdcc", "Debug", "Release", "win32", ".git",
    "build-asan", "fuzz",
}


def collect():
    roots = [
        (ROOT / "examples", lambda p: True),
        (ROOT / "test", lambda p: True),
        (ROOT / "src", lambda p: any(part.startswith("test") for part in p.parts)),
        (ROOT / "libsrc", lambda p: "test" in p.name.lower() or any(
            part.startswith("test") for part in p.parts)),
    ]
    kept = []
    skips = {"oversize": 0, "empty": 0, "nul": 0, "oserror": 0, "filtered_tree": 0}
    seen = set()
    for base, pred in roots:
        if not base.is_dir():
            continue
        for dirpath, dirnames, filenames in os.walk(base):
            dirnames[:] = [d for d in dirnames if d not in SKIP_PARTS and not d.startswith(".")]
            for fn in filenames:
                if not fn.endswith(".c"):
                    continue
                path = Path(dirpath) / fn
                rel = path.relative_to(ROOT)
                if not pred(rel):
                    skips["filtered_tree"] += 1
                    continue
                try:
                    size = path.stat().st_size
                except OSError:
                    skips["oserror"] += 1
                    continue
                if size == 0:
                    skips["empty"] += 1
                    continue
                if size > SEED_CAP:
                    skips["oversize"] += 1
                    continue
                try:
                    data = path.read_bytes()
                except OSError:
                    skips["oserror"] += 1
                    continue
                if b"\x00" in data:
                    skips["nul"] += 1
                    continue
                key = data
                if key in seen:
                    continue
                seen.add(key)
                kept.append((str(rel), data))
    CORPUS.mkdir(parents=True, exist_ok=True)
    seed_dir = CORPUS / "seeds"
    if seed_dir.exists():
        shutil.rmtree(seed_dir)
    seed_dir.mkdir()
    # One synthesized seed so calibration does not depend on the repo sample.
    hello = b"int main(void){return 1+2;}\n"
    kept.append(("fuzz/stages/corpus/seeds/hello.c", hello))
    manifest = []
    for i, (rel, data) in enumerate(kept):
        dest = seed_dir / ("%05d.c" % i)
        dest.write_bytes(data)
        manifest.append({"id": i, "bytes": len(data), "origin": rel})
    (CORPUS / "manifest.json").write_text(json.dumps(manifest))
    (CORPUS / "SKIPS.txt").write_text(
        "seed_cap_bytes=%d\n" % SEED_CAP
        + "".join("%s=%d\n" % (k, v) for k, v in sorted(skips.items()))
        + "kept=%d\n" % len(kept)
    )
    by_root = {}
    for row in manifest:
        top = row["origin"].split("/", 1)[0]
        by_root[top] = by_root.get(top, 0) + 1
    prov = HERE / "PROVENANCE.md"
    prov.write_text(
        "# Seed corpus\n\n"
        "Seeds are copies under gitignored `fuzz/stages/corpus/seeds/`. "
        "Individual files are capped at %d bytes. Generated or huge inputs "
        "above that cap are skipped. Identical file contents are stored once.\n\n"
        "Kept: %d\n\n" % (SEED_CAP, len(kept))
        + "By top directory:\n\n"
        + "".join("- `%s`: %d\n" % (k, by_root[k]) for k in sorted(by_root))
        + "\nSkips:\n\n"
        + "".join("- %s: %d\n" % (k, v) for k, v in sorted(skips.items()))
        + "\nSources walked: `examples/`, `test/`, `src/**/test*/`, "
        "`libsrc` files whose path contains `test`. "
        "One synthesized `int main(void)` seed is included for calibration.\n"
        + "Commit: `%s`\n" % commit_hash()
    )
    print("collect kept=%d skips=%s" % (len(kept), skips))
    return len(kept)


def seed_paths():
    d = CORPUS / "seeds"
    return sorted(d.glob("*.c"))


def opt_cache_dir():
    p = CORPUS / "opt"
    p.mkdir(parents=True, exist_ok=True)
    return p


def copt_rules_for(opt, cpu):
    rules = [INTRINSIC]
    if opt <= 0:
        pass
    elif opt == 1:
        rules.append(RULES[1])
    elif opt == 2:
        rules.extend([RULES[2], RULES[1]])
    else:
        rules.extend([RULES[2], RULES[1], RULES[3]])
    cpu_rule = CPU_RULES.get(cpu)
    if cpu_rule and cpu_rule.is_file():
        rules.append(cpu_rule)
    return rules


def ensure_opt(src_path, env):
    """Preprocess and compile one seed to the pre-copt .opt text. None on failure."""
    cache = opt_cache_dir() / (src_path.stem + ".opt")
    if cache.exists() and cache.stat().st_size > 0:
        return cache.read_text(encoding="utf-8", errors="replace")
    with tempfile.TemporaryDirectory(prefix="fmopt-") as td:
        td = Path(td)
        i_path = td / "t.i"
        def_path = td / "zcc_opt.def"
        def_path.write_text("")
        opt_path = td / "t.opt"
        hint, rc, text = run_argv(
            [str(ZCC), "+z80", "-compiler=sccz80", "-clib=classic", "-E", "-mz80",
             str(src_path), "-o", str(i_path)],
            td, env, timeout=TIMEOUT,
        )
        if hint == "hang" or rc != 0 or not i_path.exists():
            return None
        scc = BIN / "z88dk-sccz80"
        hint, rc, text = run_argv(
            [str(scc), "-ext=opt", "-mz80", "-zcc-opt=" + str(def_path),
             "--c1mode", "-standard-escape-chars", str(i_path), "-o", str(opt_path)],
            td, env, timeout=TIMEOUT,
        )
        if hint == "hang" or rc != 0 or not opt_path.exists():
            return None
        if extract_sigs(text):
            # Still cache it; stage mode classifies sanitizer output itself.
            pass
        data = opt_path.read_text(encoding="utf-8", errors="replace")
        if not data.strip():
            return None
        cache.write_text(data)
        return data


# --- one run ----------------------------------------------------------------

def clib_for(cpu):
    """+z80 config entries that actually select this CPU's codegen and libraries.

    8080 and 8085 are `-clib=8080` / `-clib=8085` in lib/config/z80.cfg.
    Those lines already pass `-m8080` / `-m8085`. The other four stay on
    `-clib=classic` and take `-m` as an extra flag.
    """
    if cpu in ("8080", "8085"):
        return cpu
    return "classic"


def pipeline_config(rng):
    # 60% stay on z80 so the classic library links. The other 40% draw from
    # the full set, which includes 8080 and 8085.
    if rng.random() < 0.60:
        cpu = "z80"
    else:
        cpu = rng.choice(CPUS)
    opt = rng.choice([0, 1, 2, 3])
    debug = rng.random() < 0.30
    return cpu, opt, debug


def run_pipeline(src, cpu, opt, debug, env):
    with tempfile.TemporaryDirectory(prefix="fmpz-") as td:
        td = Path(td)
        out = td / "out.bin"
        argv = [str(ZCC), "+z80", "-compiler=sccz80", "-clib=" + clib_for(cpu),
                "-m" + cpu, "-O%d" % opt]
        if debug:
            argv.append("-debug")
        argv.extend([str(src), "-o", str(out)])
        hint, rc, text = run_argv(argv, td, env)
        return argv, hint, rc, text


def _run_split(argv, cwd, env, stdin_bytes=None, timeout=TIMEOUT):
    """Like run_argv, but keep stdout and stderr apart. stdout may be asm."""
    proc = subprocess.Popen(
        argv,
        cwd=cwd,
        env=env,
        stdin=subprocess.PIPE if stdin_bytes is not None else subprocess.DEVNULL,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        start_new_session=True,
        preexec_fn=limits,
    )
    try:
        out, err = proc.communicate(stdin_bytes, timeout=timeout)
    except subprocess.TimeoutExpired:
        try:
            os.killpg(proc.pid, signal.SIGKILL)
        except OSError:
            proc.kill()
        out, err = proc.communicate()
        return "hang", None, out or b"", err or b""
    return None, proc.returncode, out or b"", err or b""


def run_stage(asm_text, cpu, opt, env, base):
    with tempfile.TemporaryDirectory(prefix="fmst-") as td:
        td = Path(td)
        cur = asm_text.encode("utf-8", "replace")
        commands = []
        logs = []
        copt = str(BIN / "z88dk-copt")
        for rule in copt_rules_for(opt, cpu):
            argv = [copt, "-m" + cpu, "-compiler=sccz80", str(rule)]
            commands.append(argv)
            hint, rc, out, err = _run_split(argv, td, env, stdin_bytes=cur)
            err_text = err.decode("utf-8", "replace")
            logs.append(err_text)
            fresh = new_sigs(extract_sigs(err_text), base)
            if hint == "hang" or fresh or (rc is not None and rc < 0):
                return commands, hint, rc, "".join(logs), "copt"
            if rc not in (0, None):
                return commands, hint, rc, "".join(logs), "copt"
            cur = out
        asm_path = td / "m.asm"
        asm_path.write_bytes(cur)
        obj = td / "m.o"
        argv = [str(BIN / "z88dk-z80asm"), "-m" + cpu, "-I" + str(LIB),
                "-o" + str(obj), str(asm_path)]
        commands.append(argv)
        hint, rc, text = run_argv(argv, td, env)
        return commands, hint, rc, "".join(logs) + text, "z80asm"


def one_case(mode, index):
    """Worker entry. Returns a dict."""
    import random
    env = campaign_env()
    base = baseline_set(load_state())
    rng = random.Random(RNG_BASE + index + (0 if mode == "pipeline" else 7_000_000))
    seeds = seed_paths()
    if not seeds:
        return {"mode": mode, "index": index, "klass": "reject", "sigs": [],
                "note": "no seeds"}
    src = seeds[rng.randrange(len(seeds))]
    cpu, opt, debug = pipeline_config(rng)
    if mode == "pipeline":
        raw = src.read_text(encoding="utf-8", errors="replace")
        mutated = mutate_c(raw, rng)
        in_path = Path(tempfile.mkdtemp(prefix="fmin-")) / "prog.c"
        in_path.write_text(mutated)
        try:
            argv, hint, rc, text = run_pipeline(in_path, cpu, opt, debug, env)
            klass, sigs = classify(hint, rc, text, mode, base)
            saved_src = mutated
            ext = ".c"
            stage = "pipeline"
        finally:
            shutil.rmtree(in_path.parent, ignore_errors=True)
    else:
        asm = None
        for _try in range(8):
            src = seeds[rng.randrange(len(seeds))]
            asm = ensure_opt(src, env)
            if asm:
                break
        if asm is None:
            return {"mode": mode, "index": index, "klass": "reject", "sigs": [],
                    "cmd": "", "src": "", "ext": ".asm", "log": "no pre-copt asm",
                    "stage": "sccz80", "cpu": cpu, "opt": opt, "debug": debug, "argv": []}
        mutated = mutate_asm(asm, rng)
        commands, hint, rc, text, stage = run_stage(mutated, cpu, opt, env, base)
        argv = commands[-1] if commands else []
        klass, sigs = classify(hint, rc, text, mode, base)
        saved_src = mutated
        ext = ".asm"
    interesting = klass in ("crash", "hang")
    rec = {
        "mode": mode,
        "index": index,
        "klass": klass,
        "sigs": sigs,
        "cmd": shell_join(argv) if argv else "",
        "argv": [str(a) for a in argv] if argv else [],
        "src": saved_src if interesting else "",
        "ext": ext,
        "log": text[-20000:] if interesting else "",
        "stage": stage if mode == "stage" else (tool_of(sigs[0], text) if sigs else "pipeline"),
        "cpu": cpu,
        "opt": opt,
        "debug": debug,
    }
    return rec


def save_raw(rec):
    if rec["klass"] not in ("crash", "hang"):
        return None
    sig = rec["sigs"][0] if rec["sigs"] else ("hang:" + rec.get("stage", rec["mode"]))
    digest = hashlib.sha256(sig.encode()).hexdigest()[:12]
    dest = CRASHES / digest
    dest.mkdir(parents=True, exist_ok=True)
    (dest / "signature.txt").write_text(sig + "\n")
    existing = sorted(dest.glob("case-*.c")) + sorted(dest.glob("case-*.asm"))
    if len(existing) >= RAW_CAP:
        return dest
    n = len(existing)
    ext = rec["ext"] if rec["ext"] in (".c", ".asm") else ".txt"
    src_path = dest / ("case-%02d%s" % (n, ext))
    src_path.write_text(rec["src"])
    (dest / ("case-%02d.cmd" % n)).write_text(rec["cmd"] + "\n")
    (dest / ("case-%02d.log" % n)).write_text(rec["log"])
    meta = {k: rec[k] for k in ("mode", "index", "klass", "sigs", "stage", "cpu", "opt", "debug", "argv")}
    (dest / ("case-%02d.json" % n)).write_text(json.dumps(meta, indent=2) + "\n")
    return dest


# --- minimize / ledger ------------------------------------------------------

def _repro_command(mode, cpu, opt, debug, src_path):
    env_prefix = "ZCCCFG=%s PATH=%s:$PATH ASAN_OPTIONS=%s UBSAN_OPTIONS=%s" % (
        shell_join([str(ZCCCFG)]), shell_join([str(BIN)]), ASAN_OPTIONS, UBSAN_OPTIONS)
    if mode == "pipeline":
        argv = [str(ZCC), "+z80", "-compiler=sccz80", "-clib=" + clib_for(cpu),
                "-m" + cpu, "-O%d" % opt]
        if debug:
            argv.append("-debug")
        argv.extend([str(src_path), "-o", "/tmp/fm-stages-repro.bin"])
        return relativize_shell(env_prefix + " " + shell_join(argv))
    # Stage: copt chain then z80asm. The shell command is a small script body.
    rules = copt_rules_for(opt, cpu)
    lines = ["set -eu", "OPT=$(mktemp)", "CUR=%s" % shell_join([str(src_path)])]
    # Use a here-doc style via cp / redirection in one line sequence.
    parts = []
    parts.append("set -eu")
    parts.append("CUR=$(mktemp)")
    parts.append("cp %s \"$CUR\"" % shell_join([str(src_path)]))
    for rule in rules:
        parts.append(
            "NEXT=$(mktemp); %s -m%s -compiler=sccz80 %s < \"$CUR\" > \"$NEXT\"; CUR=$NEXT"
            % (shell_join([str(BIN / "z88dk-copt")]), cpu, shell_join([str(rule)]))
        )
    parts.append(
        "ASM=$(mktemp --suffix=.asm); cp \"$CUR\" \"$ASM\"; %s -m%s -I%s -o/tmp/fm-stages-repro.o \"$ASM\""
        % (shell_join([str(BIN / "z88dk-z80asm")]), cpu, shell_join([str(LIB)]))
    )
    return relativize_shell(env_prefix + " sh -c " + shell_join(["; ".join(parts)]))


def _run_saved(mode, cpu, opt, debug, text):
    env = campaign_env()
    base = baseline_set(load_state())
    with tempfile.TemporaryDirectory(prefix="fmmin-") as td:
        td = Path(td)
        if mode == "pipeline":
            path = td / "p.c"
            path.write_text(text)
            argv, hint, rc, log = run_pipeline(path, cpu, opt, debug, env)
            klass, sigs = classify(hint, rc, log, mode, base)
            return klass, sigs, log
        commands, hint, rc, log, stage = run_stage(text, cpu, opt, env)
        klass, sigs = classify(hint, rc, log, mode, base)
        return klass, sigs, log


def still_bug(mode, cpu, opt, debug, text, want_klass, want_sig):
    try:
        klass, sigs, log = _run_saved(mode, cpu, opt, debug, text)
    except Exception:
        return False
    if want_klass == "hang":
        return klass == "hang"
    return want_sig in sigs


def ddmin_lines(lines, keep):
    if len(lines) < 2:
        return lines
    n = 2
    current = lines
    trials = 0
    while trials < 48 and len(current) >= 2:
        chunk = max(1, len(current) // n)
        removed = False
        start = 0
        while start < len(current):
            end = min(len(current), start + chunk)
            trial = current[:start] + current[end:]
            trials += 1
            if trial and keep(trial):
                current = trial
                removed = True
                n = max(2, n - 1)
                break
            start = end
            if trials >= 48:
                break
        if not removed:
            if n >= len(current):
                break
            n = min(len(current), n * 2)
    return current


def minimize_sig_dir(dest):
    metas = sorted(dest.glob("case-*.json"))
    if not metas:
        return None
    # Smallest source first.
    best = None
    best_len = None
    for meta_path in metas:
        meta = json.loads(meta_path.read_text())
        ext = ".c" if meta["mode"] == "pipeline" else ".asm"
        src = meta_path.with_suffix(ext)
        if not src.exists():
            # case-00.json -> case-00.c
            src = Path(str(meta_path)[: -len(".json")] + ext)
        if not src.exists():
            continue
        text = src.read_text(encoding="utf-8", errors="replace")
        if best is None or len(text) < best_len:
            best = (meta, text)
            best_len = len(text)
    if best is None:
        return None
    meta, text = best
    sig = (meta.get("sigs") or ["hang:" + meta.get("stage", meta["mode"])])[0]
    want = meta["klass"]
    mode, cpu, opt, debug = meta["mode"], meta["cpu"], meta["opt"], bool(meta.get("debug"))

    def keep(lines):
        body = "".join(lines)
        if not body.strip():
            return False
        return still_bug(mode, cpu, opt, debug, body, want, sig)

    lines = text.splitlines(keepends=True)
    if not keep(lines):
        shrunk = text
        note = "original-kept (replay did not match)"
    else:
        shrunk_lines = ddmin_lines(lines, keep)
        # Token trim on short results.
        body = "".join(shrunk_lines)
        if want != "hang" and len(body) < 4000:
            tokens = re.split(r"(\s+)", body)
            i = 0
            guard = 0
            while i < len(tokens) and guard < 40:
                guard += 1
                if not tokens[i].strip():
                    i += 1
                    continue
                trial_toks = tokens[:i] + tokens[i + 1:]
                trial = "".join(trial_toks)
                if trial.strip() and still_bug(mode, cpu, opt, debug, trial, want, sig):
                    tokens = trial_toks
                else:
                    i += 1
            body = "".join(tokens)
        shrunk = body
        note = "minimized"
    return {
        "meta": meta,
        "sig": sig,
        "text": shrunk,
        "note": note,
        "log_path": str(dest / "case-00.log"),
    }


def assign_and_write_repro(st, item, digest):
    issues = st["issues"]
    if digest in issues:
        slot = issues[digest]
    else:
        slot = {
            "id": "S%04d" % st["next_id"],
            "digest": digest,
        }
        st["next_id"] += 1
        issues[digest] = slot
    iid = slot["id"]
    meta = item["meta"]
    ext = ".c" if meta["mode"] == "pipeline" else ".asm"
    folder = REPRO / iid
    folder.mkdir(parents=True, exist_ok=True)
    src = folder / ("repro" + ext)
    src.write_text(item["text"])
    finding = "sanitizer" if str(item.get("sig", "")).startswith("ubsan:") else "crash"
    kind = ("hang " if meta["klass"] == "hang" else finding + " ") + meta.get("stage", meta["mode"])
    if meta["klass"] == "crash" and meta.get("sigs"):
        kind = finding + " " + tool_of(item["sig"], item["text"])
        if meta["mode"] == "stage":
            kind = finding + " " + meta.get("stage", "stage")
    cmd = _repro_command(meta["mode"], meta["cpu"], meta["opt"], bool(meta.get("debug")), src.resolve())
    (folder / "command.txt").write_text(relativize_shell(cmd) + "\n")
    log_src = Path(item["log_path"])
    if log_src.exists():
        log = log_src.read_text(encoding="utf-8", errors="replace")
    else:
        log = ""
    # Refresh log from the minimized input when it is cheap (not a hang).
    if meta["klass"] != "hang":
        klass, sigs, new_log = _run_saved(
            meta["mode"], meta["cpu"], meta["opt"], bool(meta.get("debug")), item["text"])
        if item["sig"] in sigs or klass == "crash":
            log = new_log
    log = strip_host_paths(log)
    (folder / "sanitizer.txt").write_text(log)
    frames = item["sig"].split("|", 1)[-1] if "|" in item["sig"] else ""
    slot.update({
        "kind": kind if meta["klass"] == "hang" else (
            finding + " " + (meta.get("stage") if meta["mode"] == "stage" else tool_of(item["sig"], log))
        ),
        "repro": str(src.relative_to(ROOT)),
        "command": relativize_shell(cmd),
        "signature": item["sig"],
        "frames": frames,
        "note": item["note"],
        "mode": meta["mode"],
        "cpu": meta.get("cpu") or "",
    })
    if meta["klass"] == "hang":
        slot["kind"] = "hang " + ("stage-" + meta.get("stage", "asm") if meta["mode"] == "stage" else "pipeline")
    return slot


def minimize_all(st):
    if not CRASHES.exists():
        return 0
    n = 0
    for dest in sorted(CRASHES.iterdir()):
        if not dest.is_dir():
            continue
        sig_file = dest / "signature.txt"
        digest = dest.name
        item = minimize_sig_dir(dest)
        if item is None:
            continue
        assign_and_write_repro(st, item, digest)
        n += 1
    st["minimized"] = n
    return n


def write_ledger(st):
    rows = sorted(st["issues"].values(), key=lambda r: r["id"])
    # possible duplicates: same first frame, different signature
    by_frame = {}
    for row in rows:
        frame = (row.get("frames") or "").split(">")[0]
        by_frame.setdefault(frame, []).append(row["id"])
    lines = [
        "# Issue ledger",
        "",
        "One row per distinct sanitizer signature or hang. "
        "Generated by `fuzz/stages/mutate_run.py`. Do not edit by hand.",
        "",
        "S0001, S0002, and S0003 are baseline seeded findings. They fire on an "
        "unmutated program and were not discovered by the mutation inputs. "
        "Any later id is campaign-discovered. `crash` means the process "
        "aborted (AddressSanitizer, or a signal). `sanitizer` means a UBSan "
        "report. With halt_on_error=0 the process does not abort. The "
        "README `crash_events` count is the recorded number of fresh "
        "sanitizer reports, not a count of process aborts.",
        "",
        "Stored commands expand `$Z88DK_ROOT` (the checkout) and "
        "`${TMPDIR:-/tmp}`.",
        "",
        "Tool provenance for every row: %s" % provenance(),
        "",
        "| id | kind | cpu | repro | signature | notes |",
        "|----|------|-----|-------|-----------|-------|",
    ]
    for row in rows:
        frame = (row.get("frames") or "").split(">")[0]
        sibs = [i for i in by_frame.get(frame, []) if i != row["id"]]
        notes = row.get("note") or ""
        if sibs and frame:
            notes = (notes + "; possible-duplicate-of " + ",".join(sibs)).strip("; ")
        sig = (row.get("signature") or "").replace("|", " / ")
        lines.append("| %s | %s | `%s` | `%s` | `%s` | %s |" % (
            row["id"], row.get("kind", ""), row.get("cpu") or "",
            row.get("repro", ""), sig, notes))
    lines.append("")
    lines.append("Full command lines (same id) follow.")
    lines.append("")
    for row in rows:
        lines.append("## %s" % row["id"])
        lines.append("")
        lines.append("```")
        lines.append(row.get("command") or "")
        lines.append("```")
        lines.append("")
        lines.append("CPU: `%s`" % (row.get("cpu") or ""))
        lines.append("")
        frames = row.get("frames") or ""
        if frames:
            lines.append("Top frames: `%s`" % frames)
            lines.append("")
    (HERE / "issues.md").write_text("\n".join(lines) + "\n")


def update_readme(st, seeds, skipped):
    readme = HERE / "README.md"
    text = readme.read_text()
    block = (
        "pipeline_tested=%d\n"
        "stage_tested=%d\n"
        "tested=%d\n"
        "clean=%d\n"
        "reject=%d\n"
        "asm_or_link=%d\n"
        "crash_events=%d\n"
        "hang_events=%d\n"
        "distinct_issues=%d\n"
        "minimized=%d\n"
        "seeds=%d\n"
        "seeds_skipped=%d\n"
    ) % (
        st["pipeline_tested"], st["stage_tested"],
        st["pipeline_tested"] + st["stage_tested"],
        st["clean"], st["reject"], st["asm_or_link"],
        st["crash_events"], st["hang_events"],
        len(st["issues"]), st["minimized"],
        seeds, skipped,
    )
    text2, n = re.subn(
        r"<!-- COUNTS-START -->.*?<!-- COUNTS-END -->",
        "<!-- COUNTS-START -->\n" + block + "<!-- COUNTS-END -->",
        text,
        count=1,
        flags=re.S,
    )
    if n != 1:
        raise SystemExit("README counts markers missing")
    readme.write_text(text2)


def skipped_count():
    p = CORPUS / "SKIPS.txt"
    if not p.exists():
        return 0
    total = 0
    for line in p.read_text().splitlines():
        if line.startswith("kept=") or line.startswith("seed_cap"):
            continue
        if "=" in line:
            total += int(line.split("=", 1)[1])
    return total


def seed_count():
    return len(seed_paths())


def record_results(st, recs):
    for rec in recs:
        klass = rec["klass"]
        if klass == "clean":
            st["clean"] += 1
        elif klass == "reject":
            st["reject"] += 1
        elif klass == "asm_or_link":
            st["asm_or_link"] += 1
        elif klass == "crash":
            st["crash_events"] += 1
            save_raw(rec)
        elif klass == "hang":
            st["hang_events"] += 1
            if not rec["sigs"]:
                rec["sigs"] = ["hang:" + rec.get("stage", rec["mode"])]
            save_raw(rec)


def inbox_pending():
    if not INBOX.is_dir():
        return []
    return sorted(INBOX.glob("*.msg"))


def batch(mode, n):
    if inbox_pending():
        print("inbox has messages; not starting a batch")
        return 75
    if not ZCC.is_file():
        raise SystemExit("missing %s — run fuzz/stages/build-asan.sh" % ZCC)
    if not seed_paths():
        collect()
    st = load_state()
    if not st.get("baseline"):
        calibrate(st)
        install_known(st)
        save_state(st)
    elif not st.get("issues"):
        install_known(st)
        save_state(st)
    key = "pipeline_tested" if mode == "pipeline" else "stage_tested"
    start = st[key]
    indexes = list(range(start, start + n))
    recs = []
    with ProcessPoolExecutor(max_workers=WORKERS) as pool:
        futs = [pool.submit(one_case, mode, i) for i in indexes]
        done = 0
        for fut in as_completed(futs):
            recs.append(fut.result())
            done += 1
            if done % 100 == 0:
                print("progress %s %d/%d" % (mode, done, n), flush=True)
    record_results(st, recs)
    st[key] = start + n
    minimize_all(st)
    st["minimized"] = len(st["issues"])
    write_ledger(st)
    update_readme(st, seed_count(), skipped_count())
    save_state(st)
    tested = st["pipeline_tested"] + st["stage_tested"]
    batch_no = tested // 500
    print(
        "working: batch %d done: tested=%d crash=%d hang=%d minimized=%d"
        % (batch_no, tested, st["crash_events"], st["hang_events"], st["minimized"])
    )
    return 0


def calibrate(st):
    """Record sanitizer signatures that fire on an unmutated hello-world."""
    env = campaign_env()
    seeds = seed_paths()
    hello = None
    for path in seeds:
        if path.read_bytes().strip() == b"int main(void){return 1+2;}":
            hello = path
            break
    if hello is None and seeds:
        hello = seeds[0]
    if hello is None:
        st["baseline"] = []
        return
    argv, hint, rc, text = run_pipeline(hello, "z80", 2, False, env)
    sigs = extract_sigs(text)
    # Direct z80asm on empty-ish module, to catch the startup alignment report
    # even when the pipeline did not reach the assembler.
    with tempfile.TemporaryDirectory(prefix="fmcal-") as td:
        td = Path(td)
        asm = td / "t.asm"
        asm.write_text("SECTION code_compiler\nld hl,1\nret\n")
        hint2, rc2, text2 = run_argv(
            [str(BIN / "z88dk-z80asm"), "-mz80", "-I" + str(LIB),
             "-o" + str(td / "t.o"), str(asm)],
            td, env,
        )
        sigs.extend(s for s in extract_sigs(text2) if s not in sigs)
    st["baseline"] = sigs
    (STATE / "baseline.json").write_text(json.dumps(sigs, indent=2) + "\n")
    (STATE / "baseline-pipeline.log").write_text(text)
    print("baseline signatures: %d" % len(sigs))
    for s in sigs:
        print("  ", s)


def _put_issue(st, digest, kind, sig, repro_rel, cmd, frames, note, mode, cpu):
    issues = st["issues"]
    if digest in issues:
        slot = issues[digest]
    else:
        slot = {"id": "S%04d" % st["next_id"], "digest": digest}
        st["next_id"] += 1
        issues[digest] = slot
    slot.update({
        "kind": kind,
        "repro": repro_rel,
        "command": cmd,
        "signature": sig,
        "frames": frames,
        "note": note,
        "mode": mode,
        "cpu": cpu,
    })
    return slot


def install_known(st):
    """Ledger the two baseline sanitizer bugs that every unmutated compile hits.

    The campaign binaries have those two checks disabled so later bugs are
    reachable. Reproduction uses the saved full-check binaries.
    """
    env = campaign_env()
    scope = BIN / "z88dk-sccz80.scope"
    align = BIN / "z88dk-z80asm.align"
    REPRO.mkdir(parents=True, exist_ok=True)
    if scope.is_file():
        folder = REPRO / "scope"
        folder.mkdir(parents=True, exist_ok=True)
        src = folder / "repro.c"
        src.write_text("int main(void){return 1;}\n")
        # Repo .gitignore ignores **/zcc_opt.def, so the repro creates an
        # empty file under /tmp instead of tracking one.
        def_path = Path("/tmp/fm-stages-scope-zcc-opt.def")
        def_path.write_text("")
        out = folder / "out.opt"
        argv = [str(scope), "-ext=opt", "-mz80", "-zcc-opt=" + str(def_path),
                "--c1mode", "-standard-escape-chars", str(src), "-o", str(out)]
        hint, rc, text = run_argv(argv, folder, env, timeout=20)
        sigs = extract_sigs(text)
        if sigs:
            sig = sigs[0]
            frames = sig.split("|", 1)[-1] if "|" in sig else ""
            cmd = (
                "touch /tmp/fm-stages-scope-zcc-opt.def && "
                "ASAN_OPTIONS=%s UBSAN_OPTIONS=%s %s"
                % (ASAN_OPTIONS, UBSAN_OPTIONS, shell_join(argv))
            )
            (folder / "command.txt").write_text(relativize_shell(cmd) + "\n")
            (folder / "sanitizer.txt").write_text(strip_host_paths(text))
            digest = hashlib.sha256(sig.encode()).hexdigest()[:12]
            _put_issue(
                st, digest, "crash sccz80", sig,
                str(src.relative_to(ROOT)), relativize_shell(cmd), frames,
                "baseline seeded, not found by the mutation campaign. "
                "AddressSanitizer aborts in reject_inline_on_object on every "
                "function. The campaign sccz80 is built with "
                "-fno-sanitize-address-use-after-scope. This row is a process abort.",
                "pipeline", "z80",
            )
            print("known scope", sig)
        else:
            print("known scope binary did not report a sanitizer error rc=%s" % rc)
    if align.is_file():
        folder = REPRO / "align"
        folder.mkdir(parents=True, exist_ok=True)
        src = folder / "repro.asm"
        src.write_text("SECTION code\n\tld hl,1\n\tret\n")
        obj = folder / "out.o"
        argv = [str(align), "-mz80", "-I" + str(LIB), "-o" + str(obj), str(src)]
        env2 = campaign_env()
        env2["UBSAN_OPTIONS"] = "halt_on_error=1:abort_on_error=1:print_stacktrace=1:symbolize=1"
        hint, rc, text = run_argv(argv, folder, env2, timeout=20)
        sigs = extract_sigs(text)
        if sigs:
            sig = sigs[0]
            frames = sig.split("|", 1)[-1] if "|" in sig else ""
            cmd = (
                "UBSAN_OPTIONS=%s ASAN_OPTIONS=%s %s"
                % (env2["UBSAN_OPTIONS"], ASAN_OPTIONS, shell_join(argv))
            )
            (folder / "command.txt").write_text(relativize_shell(cmd) + "\n")
            (folder / "sanitizer.txt").write_text(strip_host_paths(text))
            digest = hashlib.sha256(sig.encode()).hexdigest()[:12]
            _put_issue(
                st, digest, "sanitizer z80asm", sig,
                str(src.relative_to(ROOT)), relativize_shell(cmd), frames,
                "baseline seeded, not found by the mutation campaign. "
                "UBSan alignment report: a 4-byte header in front of the object "
                "leaves 8-byte types misaligned. First report is Module1List_new. "
                "The same pattern hits Section1 and ByteArray. The stored command "
                "sets halt_on_error=1, so this repro exits. It is a sanitizer "
                "finding, not a campaign process crash. Campaign z80asm is built "
                "with -fno-sanitize=alignment",
                "stage", "z80",
            )
            print("known align", sig)
        else:
            print("known align binary did not report a sanitizer error rc=%s" % rc)
    # xfwrite(NULL) on an empty section write. The campaign z80asm still has
    # this check. The report is short and does not abort, so it stays on, is
    # ledgered once, and calibrate() puts the signature in the baseline.
    asm = BIN / "z88dk-z80asm"
    if asm.is_file():
        folder = REPRO / "nonnull"
        folder.mkdir(parents=True, exist_ok=True)
        src = folder / "repro.c"
        src.write_text("int main(void){return 1;}\n")
        out = folder / "out.bin"
        argv = [str(ZCC), "+z80", "-compiler=sccz80", "-clib=classic",
                "-mz80", "-O2", str(src), "-o", str(out)]
        hint, rc, text = run_argv(argv, folder, env, timeout=20)
        sigs = [s for s in extract_sigs(text) if s.startswith("ubsan:null pointer")]
        if sigs:
            sig = sigs[0]
            frames = sig.split("|", 1)[-1] if "|" in sig else ""
            cmd = (
                "ZCCCFG=%s PATH=%s:$PATH ASAN_OPTIONS=%s UBSAN_OPTIONS=%s %s"
                % (shell_join([str(ZCCCFG)]), shell_join([str(BIN)]),
                   ASAN_OPTIONS, UBSAN_OPTIONS, shell_join(argv))
            )
            (folder / "command.txt").write_text(relativize_shell(cmd) + "\n")
            (folder / "sanitizer.txt").write_text(strip_host_paths(text))
            digest = hashlib.sha256(sig.encode()).hexdigest()[:12]
            _put_issue(
                st, digest, "sanitizer z80asm", sig,
                str(src.relative_to(ROOT)), relativize_shell(cmd), frames,
                "baseline seeded, not found by the mutation campaign. "
                "Recoverable UBSan report: xfwrite passes a null buffer to fwrite "
                "while writing an object section. Fires on an unmutated main. "
                "halt_on_error=0, the link continues, and the process does not "
                "abort. The campaign binary keeps the check. The signature is a "
                "baseline, so later runs are not counted again",
                "pipeline", "z80",
            )
            print("known nonnull", sig)
        else:
            print("known nonnull: no null-pointer report rc=%s" % rc)
    st["minimized"] = len(st["issues"])


def verify():
    st = load_state()
    if not st["issues"]:
        print("verify: no issues")
        return 0
    failed = 0
    for row in sorted(st["issues"].values(), key=lambda r: r["id"]):
        cmd = row.get("command") or ""
        kind = row.get("kind") or ""
        sig = row.get("signature") or ""
        if not cmd:
            print("FAIL %s no command" % row["id"])
            failed += 1
            continue
        try:
            proc = subprocess.run(
                cmd, shell=True, cwd="/tmp", env=campaign_env(),
                stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                timeout=TIMEOUT + 15, start_new_session=True,
            )
        except subprocess.TimeoutExpired:
            if kind.startswith("hang"):
                print("OK %s hang" % row["id"])
                continue
            print("FAIL %s unexpected timeout" % row["id"])
            failed += 1
            continue
        text = (proc.stdout + b"\n" + proc.stderr).decode("utf-8", "replace")
        if kind.startswith("hang"):
            print("FAIL %s expected hang, exited %s" % (row["id"], proc.returncode))
            failed += 1
            continue
        found = extract_sigs(text)
        ok = sig in found
        print("%s %s rc=%s" % ("OK" if ok else "FAIL", row["id"], proc.returncode))
        if not ok:
            failed += 1
            (REPRO / row["id"]).mkdir(parents=True, exist_ok=True)
            (REPRO / row["id"] / "verify-fail.log").write_text(text[-8000:])
    return 1 if failed else 0


def main(argv):
    if len(argv) < 2:
        print("usage: mutate_run.py collect|batch|verify|calibrate")
        return 2
    cmd = argv[1]
    if cmd == "collect":
        collect()
        return 0
    if cmd == "calibrate":
        STATE.mkdir(parents=True, exist_ok=True)
        st = load_state()
        if not seed_paths():
            collect()
        calibrate(st)
        save_state(st)
        return 0
    if cmd == "batch":
        mode = "pipeline"
        n = 500
        args = argv[2:]
        i = 0
        while i < len(args):
            if args[i] == "--mode":
                mode = args[i + 1]
                i += 2
            elif args[i] == "--n":
                n = int(args[i + 1])
                i += 2
            else:
                raise SystemExit("unknown arg " + args[i])
        if mode not in ("pipeline", "stage"):
            raise SystemExit("mode must be pipeline or stage")
        return batch(mode, n)
    if cmd == "known":
        STATE.mkdir(parents=True, exist_ok=True)
        st = load_state()
        install_known(st)
        write_ledger(st)
        update_readme(st, seed_count(), skipped_count() if seed_paths() else 0)
        save_state(st)
        return 0
    if cmd == "verify":
        return verify()
    raise SystemExit("unknown command " + cmd)


if __name__ == "__main__":
    sys.exit(main(sys.argv))
