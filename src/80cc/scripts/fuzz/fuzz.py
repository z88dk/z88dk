#!/usr/bin/env python3
"""Compare random programs built with 80cc against the host compiler.

  fuzz.py run [--start N] [--secs S]     try seeds from N; failures are saved
  fuzz.py check SEED...                  run saved or new seeds again
  fuzz.py reduce SEED:CELL...            shrink a failing program
  fuzz.py bisect SEED:CELL...            list the --opt-disable names that hide it

A cell is a CPU and frame mode, such as z80sp, r4kfp or 8085 (`fuzz.py cells`).
run and check use z80fp, z80sp, gbz80, 8080 and four others picked by the seed,
or every cell with --all.

The compiler is src/80cc/z88dk-80cc; --compiler names another binary. With
--base (a build of master, say) each failure also shows if the base has it.
The tools and libraries come from bin/ and lib/ of this tree. Needs clang, for
its check for uninitialised variables. Exit status is 1 if any program failed.
"""
import argparse
import concurrent.futures as cf
import os
import random
import re
import shutil
import subprocess
import sys
import tempfile
import time

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, '../../../..'))
sys.path[:0] = [HERE, os.path.join(ROOT, 'test/suites')]
from gen import gen                 # noqa: E402
from bench_measure import CPUS, NO_IX     # noqa: E402

SP = '-Cc-fomit-frame-pointer'
ALWAYS = ['z80fp', 'z80sp', 'gbz80', '8080']
CELLS = {'z80size': ('--opt-code-size', ''), 'z80spsize': (SP + ' --opt-code-size', '')}
for _cpu, _bin, _flag, _mach in CPUS:
    if _cpu in NO_IX:
        CELLS[_cpu] = (_flag, _mach)
    else:
        CELLS[_cpu + 'fp'] = (_flag, _mach)
        CELLS[_cpu + 'sp'] = (_flag + ' ' + SP, _mach)

AST_PASSES = ['fold', 'prop', 'simplify', 'strength-reduce', 'cse', 'licm', 'dse',
              'dead-code', 'inline']
A = None        # the command line
ENV = {}        # 'new' and 'base' -> environment that finds that compiler


def sh(cmd, env=None, cwd=None, timeout=60):
    try:
        return subprocess.run(cmd, shell=True, capture_output=True, text=True, env=env,
                              cwd=cwd, timeout=timeout, errors='replace')
    except subprocess.TimeoutExpired:
        return None


def newdir():
    return tempfile.mkdtemp(dir=A.work + '/tmp')


def results(text):
    return '\n'.join(x for x in text.splitlines() if x[:1] == 'f' and ' ' in x)


def host(src, d):
    """The right answer, or None for a program that is not valid or too slow."""
    answer = []
    for opt in ('-O1', '-O0'):
        exe = f'{d}/host{opt}'
        r = sh(f'clang -Wno-everything -Werror=return-type -Werror=uninitialized'
               f' -Werror=conditional-uninitialized {opt} -fwrapv -fno-strict-aliasing -DHOST {src} -o {exe}')
        if r is None or r.returncode:
            return None
        r = sh(exe, timeout=10)
        if r is None or r.returncode:
            return None
        answer.append(r.stdout.strip())
    return answer[0] if answer[0] == answer[1] else None


def target(src, cell, which, d, extra=''):
    """What the program prints on the target, or BUILD, CTIMEOUT or RTIMEOUT."""
    flags, mach = CELLS[cell]
    exe = f'{d}/{which}_{cell}.bin'
    if os.path.exists(exe):
        os.remove(exe)
    r = sh(f'zcc +test {flags} {extra} -compiler=80cc -O2 -vn {src} -lm -o {exe}', ENV[which], d)
    if r is None:
        return 'CTIMEOUT'
    if r.returncode or not os.path.exists(exe):
        return 'BUILD ' + (r.stderr + r.stdout)[-300:]
    r = sh(f'z88dk-ticks -w 1 {mach} -lua {HERE}/device.lua {exe}', ENV[which], d, 40)
    if r is None or 'Ticks' not in r.stdout:
        return 'RTIMEOUT'
    return results(r.stdout)


def saved(n, name='p.c'):
    return f'{A.work}/bad/{n}/{name}'


def first_diff(want, got):
    if got[:1] != 'f':
        return got or 'no output'
    for a, b in zip(want.splitlines(), got.splitlines()):
        if a != b:
            return f'want {a}\n    got  {b}'
    return 'output cut short'


# --- run, check -----------------------------------------------------------

def one_seed(n, end=None):
    if end and time.time() > end:
        return None
    d = newdir()
    try:
        src = d + '/p.c'
        with open(src, 'w') as f:
            f.write(gen(n))
        want = host(src, d)
        if want is None:
            return n, 'skipped', []
        rest = sorted(c for c in CELLS if c not in ALWAYS)
        cells = ALWAYS + (rest if A.all else random.Random(n).sample(rest, 4))
        bad = []
        for c in cells:
            got = target(src, c, 'new', d)
            if got != want:
                base = ''
                if A.base:
                    base = ' (base ok)' if target(src, c, 'base', d) == want else ' (base fails too)'
                bad.append(f'{n}:{c}{base}\n    {first_diff(want, got)}')
        if bad:
            os.makedirs(f'{A.work}/bad/{n}', exist_ok=True)
            shutil.copy(src, saved(n))
        return n, 'bad' if bad else 'ok', bad
    finally:
        shutil.rmtree(d)


def report(seeds, end=None):
    count = {'ok': 0, 'bad': 0, 'skipped': 0}
    last = None
    with cf.ThreadPoolExecutor(A.jobs) as ex:
        for r in ex.map(lambda n: one_seed(n, end), seeds):
            if r is None:
                continue
            last = r[0]
            count[r[1]] += 1
            for b in r[2]:
                print(b, flush=True)
    print(f'last seed {last}:', ', '.join(f'{v} {k}' for k, v in count.items()))
    if count['bad']:
        print(f'failing programs are in {A.work}/bad')
    if not count['ok'] and not count['bad']:
        print('nothing was tested: is clang installed?')
        return 1
    return 1 if count['bad'] else 0


# --- reduce ---------------------------------------------------------------

def still_bad(lines, cell, d):
    """Wrong output, not a failed build: a cut can easily break the program."""
    src = d + '/r.c'
    with open(src, 'w') as f:
        f.write('\n'.join(lines) + '\n')
    want = host(src, d)
    if not want:
        return False
    got = target(src, cell, 'new', d)
    if got == want or got[:5] == 'BUILD' or got == 'CTIMEOUT':
        return False
    return not A.base_ok or target(src, cell, 'base', d) == want


def spans(L):
    """Single lines and brace-matched blocks, longest first."""
    U = []
    for i, line in enumerate(L):
        U.append((i, i + 1))
        s = line.rstrip()
        if s.endswith('{') or (s.endswith('B') and '{' in s):
            depth = 0
            for j in range(i, len(L)):
                depth += L[j].count('{') - L[j].count('}')
                if j > i and depth <= 0:
                    U.append((i, j + 1))
                    break
    return sorted(U, key=lambda u: u[0] - u[1])


def simpler(line):
    """The line with one (type)(...) made a constant or one of its operands."""
    for m in re.finditer(r'\((u8|s8|u16|s16|u32)\)\(', line):
        depth = 0
        for j in range(m.end() - 1, len(line)):
            depth += (line[j] == '(') - (line[j] == ')')
            if depth == 0:
                break
        head, tail, inner = line[:m.start()], line[j + 1:], line[m.end():j]
        yield f'{head}({m[1]})1{tail}'
        for q in re.finditer(r' (\+|-|\*|&|\||\^|<<|>>|/|%) ', inner):
            a, b = inner[:q.start()], inner[q.end():]
            if a.count('(') == a.count(')') and b.count('(') == b.count(')'):
                yield f'{head}({m[1]}){a}{tail}'
                yield f'{head}({m[1]}){b}{tail}'


def drop_functions(L, bad):
    for k in range(9):
        M = [x for x in L if f'show("f{k}"' not in x]
        at = [i for i in range(len(M) - 1)
              if re.search(rf'\bf{k}\((?!u32\))', M[i]) and M[i + 1] == '{']
        if at:
            end = M.index('}', at[0])
            M = M[:at[0]] + M[end + 1:]
            if bad(M):
                L = M
    return L


def reduce_one(job):
    n, cell = job
    d = newdir()
    end = time.time() + A.secs

    def bad(lines):
        return still_bad(lines, cell, d)
    try:
        src = saved(n)
        with open(src) as f:
            L = f.read().split('\n')
        if not bad(L):
            return f'{n}:{cell} does not fail with wrong output'
        L = drop_functions(L, bad)
        changed = True
        while changed and time.time() < end:
            changed = False
            k = 0
            while time.time() < end:
                U = spans(L)
                if k >= len(U):
                    break
                a, b = U[k]
                keep = any(x[:1] == '#' or 'printf' in x for x in L[a:b])
                if not keep and bad(L[:a] + L[b:]):
                    L = L[:a] + L[b:]
                    changed = True
                else:
                    k += 1
            for i in range(len(L)):
                again = True
                while again and time.time() < end:
                    again = False
                    for s in simpler(L[i]):
                        if time.time() > end:
                            break
                        if bad(L[:i] + [s] + L[i + 1:]):
                            L[i] = s
                            changed = again = True
                            break
        out = saved(n, f'min_{cell}.c')
        with open(out, 'w') as f:
            f.write('\n'.join(L) + '\n')
        note = '' if time.time() < end else ' (out of time: more --secs may shrink it further)'
        want, got = host(out, d), target(out, cell, 'new', d)
        # A second compiler for the same target: a wrong answer from it too
        # points at the program or a library, not at 80cc.
        r = sh(f'zcc +test -compiler=sccz80 -DNI= -vn {out} -lm -o {d}/s.bin'
               f' && z88dk-ticks -w 1 -lua {HERE}/device.lua {d}/s.bin', ENV['new'], d)
        agree = 'agrees' if r and results(r.stdout) == want else 'does not agree'
        body = [x for x in L if not re.match(r'(#|typedef|static void show|  printf|$)', x)]
        return '\n'.join([f'===== {out}{note}', f'sccz80 {agree} with the host',
                          '    ' + first_diff(want, got)] + body)
    finally:
        shutil.rmtree(d)


# --- bisect ---------------------------------------------------------------

def option_names():
    with open(os.path.join(HERE, '../../OPTIONS.md')) as f:
        names = re.findall(r'^\| `([a-z0-9-]+)`', f.read(), re.M)
    return list(dict.fromkeys(names + AST_PASSES))


def bisect(jobs):
    names = option_names()
    for n, cell in jobs:
        src = saved(n, f'min_{cell}.c')
        if not os.path.exists(src):
            src = saved(n)
        d = newdir()
        try:
            want = host(src, d)
            if want is None:
                print(f'{n}:{cell} the host does not accept {src}')
                continue
            if target(src, cell, 'new', d) == want:
                print(f'{n}:{cell} passes')
                continue

            def hides(name):
                q = tempfile.mkdtemp(dir=d)
                return target(src, cell, 'new', q, '-Cc--opt-disable=' + name) == want
            with cf.ThreadPoolExecutor(A.jobs) as ex:
                hit = [x for x, h in zip(names, ex.map(hides, names)) if h]
            print(f'{n}:{cell} hidden by:', ' '.join(hit) or 'no single option', flush=True)
        finally:
            shutil.rmtree(d)


# --- command line ---------------------------------------------------------

def use_compiler(which, path):
    """zcc finds z88dk-80cc on PATH, so give each binary a directory of its own. The copt
    beside it, or else the one built in this tree, goes with it: the two work as a pair."""
    path = os.path.abspath(path)
    if not os.access(path, os.X_OK):
        sys.exit(f'no compiler at {path}')
    d = newdir()
    shutil.copy(path, d + '/z88dk-80cc')
    for copt in (os.path.dirname(path) + '/z88dk-copt', ROOT + '/src/copt/z88dk-copt'):
        if os.access(copt, os.X_OK):
            shutil.copy(copt, d + '/z88dk-copt')
            break
    ENV[which] = dict(os.environ, PATH=f'{d}:{ROOT}/bin:' + os.environ['PATH'],
                      ZCCCFG=ROOT + '/lib/config')
    return d


def cell_job(s):
    n, _, cell = s.partition(':')
    if cell not in CELLS:
        raise argparse.ArgumentTypeError(f'{s}: want SEED:CELL, with a cell from `fuzz.py cells`')
    return n, cell


def main():
    global A
    com = argparse.ArgumentParser(add_help=False)
    com.add_argument('--compiler', default=os.path.join(HERE, '../../z88dk-80cc'))
    com.add_argument('--base', help='a second 80cc, to compare failures with')
    com.add_argument('--work', default=os.path.join(tempfile.gettempdir(), '80cc-fuzz'),
                     help='where failing programs are kept (default %(default)s)')
    com.add_argument('-j', '--jobs', type=int, default=max(1, (os.cpu_count() or 2) - 1))
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest='cmd', required=True)
    p = sub.add_parser('run', parents=[com])
    p.add_argument('--start', type=int, default=None, help='first seed (default: random)')
    p.add_argument('--secs', type=float, default=60)
    p.add_argument('--all', action='store_true', help='every cell for each seed')
    p = sub.add_parser('check', parents=[com])
    p.add_argument('seeds', type=int, nargs='+')
    p.add_argument('--all', action='store_true', help='every cell for each seed')
    p = sub.add_parser('reduce', parents=[com])
    p.add_argument('jobs_', metavar='SEED:CELL', type=cell_job, nargs='+')
    p.add_argument('--secs', type=float, default=70, help='time for each program')
    p.add_argument('--base-ok', action='store_true', help='keep only what --base gets right')
    p = sub.add_parser('bisect', parents=[com])
    p.add_argument('jobs_', metavar='SEED:CELL', type=cell_job, nargs='+')
    sub.add_parser('cells')
    A = ap.parse_args()
    if A.cmd == 'cells':
        print(' '.join(CELLS))
        return 0
    if A.cmd == 'reduce' and A.base_ok and not A.base:
        ap.error('--base-ok needs --base')
    A.work = os.path.abspath(A.work)
    os.makedirs(A.work + '/tmp', exist_ok=True)
    dirs = [use_compiler('new', A.compiler)]
    if A.base:
        dirs.append(use_compiler('base', A.base))
    try:
        if A.cmd == 'run':
            lo = random.randrange(10**6, 10**8) if A.start is None else A.start
            print('first seed', lo, flush=True)
            return report(range(lo, lo + 100000), time.time() + A.secs)
        if A.cmd == 'check':
            return report(A.seeds)
        for n, _ in A.jobs_:
            if not os.path.exists(saved(n)):
                os.makedirs(f'{A.work}/bad/{n}', exist_ok=True)
                with open(saved(n), 'w') as f:
                    f.write(gen(int(n)))
        if A.cmd == 'bisect':
            bisect(A.jobs_)
        else:
            with cf.ThreadPoolExecutor(A.jobs) as ex:
                for r in ex.map(reduce_one, A.jobs_):
                    print(r, flush=True)
        return 0
    finally:
        for d in dirs:
            shutil.rmtree(d)


if __name__ == '__main__':
    sys.exit(main())
