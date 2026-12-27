#!/usr/bin/env python3
"""Random C programs for fuzz.py. `gen.py SEED` prints one.

A program is a set of functions with few parameters and locals, mostly chars,
and nested loops, calls and global stores. main() calls each function three
times and prints its result and a hash of the globals.

The globals include 2D arrays, an array of structs with bit-fields, and pointers
into them, which are read and written in the many ways C has to spell one element.
Calls go to the function by name or through a pointer, with stacked, fastcall and
variadic arguments. Only values are compared, never the layout of a struct or an
address, as those differ from the host.

A program can also have any of these parts:
  - a device: volatile registers of all sizes, and a port, that give a new value at each
    read (device.lua). The host counts the accesses that the source has, so one that the
    compiler drops, joins or repeats gives another result
  - floats: only values that a float holds exactly, as the last bit may differ
  - long long

A seed always gives the same program: any change to the order of the random
draws gives every old seed a new meaning. The programs assume 16-bit wrapping,
which casts make true on the host too.
"""
import random
import sys

TYPES = ['u8', 'u8', 'u8', 's8', 'u16', 'u16', 's16', 'u32']
UNSIGNED = {'s8': 'u8', 's16': 'u16'}
BITS = {'u8': 8, 'u16': 16, 'u32': 32}
CONSTS = {
    'u8': [0, 1, 2, 7, 15, 31, 127, 128, 200, 255],
    's8': [0, 1, -1, 5, -128, 127],
    'u16': [0, 1, 3, 255, 256, 257, 1000, 32768, 65535],
    's16': [0, 1, -1, 300, -300, 32767],
    'u32': [0, 1, 255, 65535, 65536, 305419896],
}
DIVISORS = [2, 3, 7, 8, 10, 16, 64, 100, 128, 200, 255, 256, 300, 1000, 32767]

# B stops a host program that loops for too long, so the seed is skipped.
# ping() overwrites the stack below the caller, so a stale read shows.
PRELUDE = r'''#include <stdio.h>
typedef unsigned char u8; typedef signed char s8; typedef unsigned short u16; typedef short s16;
#ifdef HOST
#include <stdlib.h>
static unsigned budget; 
#define B if (++budget > 6000) exit(3);
typedef unsigned int u32; typedef int s32;
#define NI __attribute__((noinline))
#else
#define B
typedef unsigned long u32; typedef long s32;
#ifndef NI
#define NI __attribute__((noinline))
#endif
#endif
u8 gb[8]; u16 gw[8]; u32 gl; u8 g8; u16 g16; s8 gs; static u16 seq;
NI void ping(void) { volatile u8 a[6]; u8 i; for (i = 0; i < 6; i++) a[i] = 0xA5; seq += a[2]; }
NI void note(u16 v) { seq = (u16)(seq * 31 + v); }
NI u8 get8(void) { seq = (u16)(seq * 5 + 77); return (u8)(seq >> 3); }
NI s8 gets8(void) { seq = (u16)(seq * 7 + 13); return (s8)(seq >> 5); }
NI u16 get16(void) { seq = (u16)(seq * 9 + 101); return seq; }
NI u8 pa(u8 a, u8 b) { return (u8)(a * 3 + b); }
static u8 pb(u8 a) { return (u8)(a ^ 0x5A); }
NI u16 pc(u16 a, u8 b, u16 c) { return (u16)((u16)(a * 2) + b - c); }
static u16 pd(u16 a, u16 b) { return (u16)(a > b ? a - b : b); }
NI u8 pe(u8 a) { return (u8)(a + 1); }
static u8 (*const fp[2])(u8) = { pe, pb };

/* calls through pointers, and with register arguments */
#ifdef HOST
#define FC
#else
#define FC __z88dk_fastcall
#pragma printf "%s %x %04x %02x %u %d"
#endif
NI u8 fa(u8 a, u8 b) FC { return (u8)(a * 3 + b); }
NI u16 fc(u16 a, u8 b, u16 c) FC { return (u16)((u16)(a * 2) + b - c); }
NI u16 fd(u16 a, u16 b) FC { return (u16)(a > b ? a - b : b); }
NI u8 fe(u8 a) FC { return (u8)(a + 1); }
NI u32 fw(u16 a, u32 b) FC { return (u32)(b + a); }
u8 (*qa)(u8, u8) FC = fa; u16 (*qc)(u16, u8, u16) FC = fc; u16 (*qd)(u16, u16) FC = fd;
u8 (*qe)(u8) FC = fe; u32 (*qw)(u16, u32) FC = fw; u8 (*sa)(u8, u8) = pa; u16 (*sc)(u16, u8, u16) = pc;
char vb[24]; int (*vp)(char *, const char *, ...) = sprintf;
NI void vnote(void) { u8 i; for (i = 0; vb[i]; i++) seq = (u16)(seq * 31 + (u8)vb[i]); }

/* arrays, structs and pointers into them */
struct S { u8 c; u16 w; unsigned a:3; unsigned b:7; u16 v[4]; unsigned d:11; signed e:4; u8 t[2][4]; u32 l; unsigned f:16; };
u8 m8[3][5]; u16 m16[3][4]; s16 ms[2][4]; u32 ml[2][4]; struct S st[3], *sp = st;
u8 (*r8)[5] = m8; u16 (*r16)[4] = m16; u16 *p16 = m16[1] + 1; u8 *p8 = &m8[1][2];
NI u16 sum16(u16 *p, u8 n) { u16 r = 0; while (n--) r += *p++; return r; }
NI u16 sum8(u8 *p, u8 n) { u16 r = 1; u8 i; for (i = 0; i < n; i++) r = (u16)(r * 3 + p[i]); return r; }
NI void put16(u16 *p, u16 x) { *p ^= x; }
NI void bump(struct S *p) { p->b += 3; p->w++; p->e -= 1; p->v[1] += p->a; }
NI void setup(void)
{
  u8 i, j;
  for (i = 0; i < 3; i++) {
    for (j = 0; j < 5; j++) m8[i][j] = (u8)(i * 50 + j * 7 + 3);
    for (j = 0; j < 4; j++) { m16[i][j] = (u16)(i * 1000 + j * 77 + 5); st[i].v[j] = (u16)(i * 300 + j); }
    st[i].c = (u8)(i + 9); st[i].w = (u16)(i * 700 + 1); st[i].a = i + 3; st[i].b = i * 40 + 11; st[i].d = i * 900 + 100;
    st[i].e = i - 2; st[i].l = (u32)70000UL * (i + 1); st[i].f = (u16)(i * 30000U + 5);
    for (j = 0; j < 4; j++) { st[i].t[0][j] = (u8)(i + j); st[i].t[1][j] = (u8)(j * 60 + i); }
  }
  for (i = 0; i < 2; i++) for (j = 0; j < 4; j++) { ms[i][j] = (s16)(i * 400 - j * 90); ml[i][j] = (u32)i * 100000UL + j; }
}
NI u16 state(void)
{
  u16 h = 7; u8 i, j;
  for (i = 0; i < 3; i++) {
    struct S *p = &st[i];
    for (j = 0; j < 5; j++) h = (u16)(h * 5 + m8[i][j]);
    for (j = 0; j < 4; j++) h = (u16)(h * 3 + m16[i][j] + p->v[j] * 7 + p->t[0][j] * 11 + p->t[1][j] * 13);
    h = (u16)(h * 3 + p->c + p->w * 5); h = (u16)(h * 3 + p->a + p->b * 9); h = (u16)(h * 3 + p->d + (u16)p->e * 9);
    h = (u16)(h * 3 + (u16)p->l + (u16)(p->l >> 16) * 9 + (u16)p->f);
  }
  for (i = 0; i < 2; i++) for (j = 0; j < 4; j++) h = (u16)(h * 3 + (u16)ms[i][j] + (u16)ml[i][j] + (u16)(ml[i][j] >> 16));
  return h;
}'''

DEVICE = r'''
/* RDn(lvalue, byte of the device), WRn(lvalue, byte, value), OPn(lvalue, byte, operator, value) */
#ifdef HOST
static u8 dreads[32], dhash[32];
static u8 dev_rd(int i) { u8 n = dreads[i]++; return (u8)((n * 73 + i * 31 + 17) & 0xff ^ (n >> 2)); }
static void dev_wr(int i, u8 v) { dhash[i] = (u8)(dhash[i] * 7 + v + 1); }
static u32 dev_rdn(int i, int n) { u32 r = 0; int k; for (k = 0; k < n; k++) r |= (u32)dev_rd(i + k) << (8 * k); return r; }
static void dev_wrn(int i, int n, u32 v) { int k; for (k = 0; k < n; k++) dev_wr(i + k, (u8)(v >> (8 * k))); }
#define RD8(lv, i) dev_rd(i)
#define RD16(lv, i) ((u16)dev_rdn(i, 2))
#define RD32(lv, i) dev_rdn(i, 4)
#define WR8(lv, i, v) dev_wr(i, (u8)(v))
#define WR16(lv, i, v) dev_wrn(i, 2, (u16)(v))
#define WR32(lv, i, v) dev_wrn(i, 4, v)
#define OP8(lv, i, op, v) { u8 o_ = dev_rd(i); o_ op v; dev_wr(i, o_); }
#define OP16(lv, i, op, v) { u16 o_ = (u16)dev_rdn(i, 2); o_ op v; dev_wrn(i, 2, o_); }
#define STEP8(lv, i, op) { u8 o_ = dev_rd(i); o_ op; dev_wr(i, o_); }
#define STEP16(lv, i, op) { u16 o_ = (u16)dev_rdn(i, 2); o_ op; dev_wrn(i, 2, o_); }
#define STEP32(lv, i, op) { u32 o_ = dev_rdn(i, 4); o_ op; dev_wrn(i, 4, o_); }
#define DPTR(e, i) (i)
typedef int dptr;
#define PRD(p, k) dev_rd((p) + (k))
#define PWR(p, k, v) dev_wr((p) + (k), (u8)(v))
#define DREADS(i) dreads[i]
#define DHASH(i) dhash[i]
#else
extern volatile u8 dv, da[4]; extern volatile u16 dw, dwa[2]; extern volatile u32 dl;
typedef struct { u8 c; u16 w; } dregs; extern volatile dregs ds; extern volatile struct { u8 c; u16 w; } dt;
extern struct { u8 plain; volatile u8 m; } dm;
#asm
    PUBLIC _dv, _da, _dw, _dwa, _dl, _ds, _dt, _dm
    defc _dv = 0xE000
    defc _da = 0xE004
    defc _dw = 0xE008
    defc _dwa = 0xE00A
    defc _ds = 0xE011
    defc _dt = 0xE014
    defc _dl = 0xE018
    defc _dm = 0xE01C
#endasm
#ifdef __Z80__
__sfr __at 0x40 dport;
#else
#define dport (*(volatile u8 *)0xE010)
#endif
volatile u8 *dp = da; volatile u16 *dpw = dwa;
#define RD8(lv, i) (lv)
#define RD16(lv, i) (lv)
#define RD32(lv, i) (lv)
#define WR8(lv, i, v) lv = (u8)(v)
#define WR16(lv, i, v) lv = (u16)(v)
#define WR32(lv, i, v) lv = (v)
#define OP8(lv, i, op, v) lv op v;
#define OP16(lv, i, op, v) lv op v;
#define STEP8(lv, i, op) (lv) op
#define STEP16(lv, i, op) (lv) op
#define STEP32(lv, i, op) (lv) op
#define DPTR(e, i) (e)
typedef volatile u8 *dptr;
#define PRD(p, k) (p)[k]
#define PWR(p, k, v) (p)[k] = (u8)(v)
#define DREADS(i) ((volatile u8 *)0xE040)[i]
#define DHASH(i) ((volatile u8 *)0xE060)[i]
#endif
NI u8 dread(dptr p) { u8 a = PRD(p, 0); a = PRD(p, 0); return (u8)(a ^ PRD(p, 1)); }
NI void dwrite(dptr p, u8 v) { PWR(p, 0, v); PWR(p, 0, v); PWR(p, 1, v + 1); }
NI u8 dwait(dptr p) { u8 n = 0; while (PRD(p, 0) & 3) n++; return n; }
#ifdef HOST
NI void dstep(dptr p) { STEP8(, p, ++); STEP8(, p, ++); }
NI u16 dtwice(int p) { STEP16(, p, ++); STEP16(, p, --); return RD16(, p); }
#else
NI void dstep(dptr p) { (*p)++; (*p)++; }
NI u16 dtwice(volatile u16 *p) { (*p)++; (*p)--; return *p; }
#endif
NI u16 dev_state(void) { u16 h = 1; u8 i; for (i = 0; i < 32; i++) h = (u16)(h * 5 + DREADS(i) + DHASH(i) * 3); return h; }'''

# (lvalue on the target, byte of the device), by size. %s is an index below 4 or 2.
REGS = {8: [('dv', '0'), ('da[%s]', '4 + %s'), ('*(da + %s)', '4 + %s'), ('dp[%s]', '4 + %s'), ('*dp', '4'),
            ('ds.c', '17'), ('dt.c', '20'), ('(&ds)->c', '17'), ('dport', '16'), ('dm.m', '29'),
            ('(*(volatile u8 *)0xE002)', '2')],
        16: [('dw', '8'), ('dwa[%s]', '10 + 2 * %s'), ('dpw[%s]', '10 + 2 * %s'), ('*dpw', '10'), ('ds.w', '18'),
             ('dt.w', '21'), ('(&dt)->w', '21')],
        32: [('dl', '24')]}

FLOATS = r'''
/* a value for an int, if it has one there */
#define FI(x) ((x) > (float)-30000 && (x) < (float)30000 ? (s16)(x) : (s16)77)
struct FS { float f; u8 c; float g, h[3]; };
float gf, fla[4], fl2[2][3], *fp4 = fla; struct FS fs[2], *fsp = fs;
NI float fadd(float a, float b) { return a + b; }
NI float fsel(u8 c, float a, float b) { return c ? a : b; }
NI float ffast(float a) FC { return a - (float)1; }
float (*fqa)(float, float) = fadd;
NI u16 flt_state(void)
{
  u16 h = (u16)FI(gf); u8 i, j;
  for (i = 0; i < 4; i++) h = (u16)(h * 3 + (u16)FI(fla[i]));
  for (i = 0; i < 2; i++) { for (j = 0; j < 3; j++) h = (u16)(h * 3 + (u16)FI(fl2[i][j]) + (u16)FI(fs[i].h[j]) * 5);
    h = (u16)(h * 3 + (u16)FI(fs[i].f) + (u16)FI(fs[i].g) * 5 + fs[i].c); }
  return h;
}'''
FLOAT_LV = [('gf', 0), ('fla[%s]', 4), ('*(fla + %s)', 4), ('fp4[%s]', 4), ('*fp4', 0), ('fl2[1][%s]', 2), ('fl2[%s][2]', 2), ('*(fl2[%s] + 1)', 2),
            ('fs[%s].f', 2), ('fs[%s].g', 2), ('(fsp + %s)->f', 2), ('fsp[%s].g', 2), ('fs[1].h[%s]', 2), ('fs[0].f', 0),
            ('fla[0]', 0), ('fl2[0][0]', 0), ('*(fsp->h + %s)', 2)]

LONGLONG = r'''
typedef unsigned long long u64; typedef long long s64;
struct QS { u64 q; u8 c; s64 r; };
u64 gq, lqa[4]; s64 sq2[2][2]; struct QS qs[2], *qsp = qs;
NI u64 qadd(u64 a, u16 b) { return a + b; }
NI u16 qmid(u64 a) { return (u16)(a >> 20); }
u64 (*qqa)(u64, u16) = qadd;
NI u16 qfold(u64 a) { return (u16)((u16)a + (u16)(a >> 16) * 3 + (u16)(a >> 32) * 5 + (u16)(a >> 48) * 7); }
NI u16 ll_state(void)
{
  u16 h = qfold(gq); u8 i;
  for (i = 0; i < 4; i++) h = (u16)(h * 3 + qfold(lqa[i]));
  for (i = 0; i < 2; i++) h = (u16)(h * 3 + qfold((u64)sq2[i][0]) + qfold((u64)sq2[i][1]) * 5 + qfold(qs[i].q) + qfold((u64)qs[i].r) + qs[i].c);
  return h;
}'''
LL_LV = [('gq', 0), ('lqa[%s]', 4), ('*(lqa + %s)', 4), ('lqa[0]', 0), ('sq2[%s][1]', 2), ('sq2[0][%s]', 2), ('*(sq2[%s] + 1)', 2),
         ('qs[%s].q', 2), ('qs[%s].r', 2), ('(qsp + %s)->q', 2), ('qsp->r', 0), ('qs[0].q', 0)]

# name: (element type, rows, columns, a pointer to its rows)
ARRAYS = {'m8': ('u8', 3, 5, 'r8'), 'm16': ('u16', 3, 4, 'r16'),
          'ms': ('s16', 2, 4, None), 'ml': ('u32', 2, 4, None)}
FIELDS = ['a', 'b', 'd', 'e', 'f']          # the bit-fields of struct S

# A local with the name of a global hides it: its declaration, the first thing in it with
# that thing's type, and what is added up at the end of the block.
LOCALS = {
    'm8': ('u8 m8[3][5] = {{1, 2, 3, 4, 5}, {250, 129, 7}, {9}};', ['m8[0][0]', '**m8'], 'u8', '(u16)sum8(&m8[0][0], 15)'),
    'm16': ('u16 m16[3][4] = {{500, 2, 65535, 4}, {250, 32768}, {9}};', ['m16[0][0]', '**m16'], 'u16', '(u16)sum16(&m16[0][0], 12)'),
    'ms': ('s16 ms[2][4] = {{-500, 2, 32767, 4}, {250, -9}};', ['ms[0][0]', '**ms'], 's16', '(u16)sum16((u16 *)&ms[0][0], 8)'),
    'ml': ('u32 ml[2][4] = {{100000UL, 2, 4294967295UL, 4}, {250, 70000UL}};', ['ml[0][0]', '**ml'], 'u32',
           '(u16)ml[0][0] + (u16)(ml[0][0] >> 16) * 3 + (u16)ml[0][1] * 5 + (u16)(ml[1][3] >> 8)'),
    'lc': ('struct LC lc[2] = {{200, 9, 300}, {7, 8, 9}};', ['lc[0].c', '(*lc).c'], 'u8', 'lc[0].c + lc[0].d * 3 + lc[0].w * 5 + lc[1].c'),
    'lw': ('struct LW lw[2] = {{40000U, 9}, {7, 8}};', ['lw[0].w', '(&lw[0])->w'], 'u16', 'lw[0].w + lw[0].x * 3 + lw[1].w'),
    'll': ('struct LL ll[2] = {{400000UL, 9}, {7, 8}};', ['ll[0].l', '(*ll).l'], 'u32',
           '(u16)ll[0].l + (u16)(ll[0].l >> 16) * 3 + ll[0].c * 5 + (u16)ll[1].l'),
    'lu': ('union LU lu; lu.l = 0x12345678UL;', ['lu.l'], 'u32', '(u16)lu.l + (u16)(lu.l >> 16) * 3')}
LOCAL_TYPES = r'''
struct LC { u8 c, d; u16 w; }; struct LW { u16 w; u8 x; }; struct LL { u32 l; u8 c; }; union LU { u32 l; u8 b; };'''
LOCALS_FLT = {
    'fla': 'float fla[4] = {1, 2, 3, 4};', 'fl2': 'float fl2[2][3] = {{1, 2, 3}, {4, 5, 6}};',
    'fs': 'struct FS fs[2] = {{1, 2, 3, {4, 5, 6}}, {7, 8, 9, {10, 11, 12}}};'}
LOCALS_LL = {
    'lqa': 'u64 lqa[4] = {1, 200, 70000UL, 4};', 'sq2': 's64 sq2[2][2] = {{-1, 2}, {3, -70000L}};',
    'qs': 'struct QS qs[2] = {{1, 2, 3}, {4, 5, 6}};'}

SHOW = r'''static void show(const char *n, u32 r) { u8 i; u16 h = 0; for (i = 0; i < 8; i++) h = (u16)(h * 33 + gb[i] + gw[i]);
  printf("%s %04x%04x %04x %04x%04x %02x %04x %02x %04x\n", n, (unsigned)(u16)(r >> 16), (unsigned)(u16)r, (unsigned)h, (unsigned)(u16)(gl >> 16), (unsigned)(u16)gl, (unsigned)g8, (unsigned)(u16)(g16 + seq), (unsigned)(u8)gs, (unsigned)(u16)state()); }'''


class Gen:
    """vs is a list of (name, type) in scope; ctrs the loop counters, which a
    loop body must not write."""

    def __init__(self, seed):
        self.R = random.Random(seed)
        self.n_index = 0
        table = [(.45, self.device, DEVICE, 'dev_state()'), (.3, self.floats, FLOATS, 'flt_state()'),
                 (.3, self.longlong, LONGLONG, 'll_state()')]
        table = [x for x in table if self.R.random() < x[0]]
        self.parts = [x[1] for x in table]
        self.prelude = PRELUDE + LOCAL_TYPES + ''.join(x[2] for x in table)
        self.state = ' + '.join(['state()'] + [x[3] for x in table])

    def const(self, t):
        v = self.R.choice(CONSTS[t])
        return f'({t}){v}' if v >= 0 else f'({t})({v})'

    def leaf(self, t, vs, glob):
        R = self.R
        same = [v for v in vs if v[1] == t] or vs
        if glob and R.random() < .30:
            return f'({t})' + self.read(vs)
        if glob and R.random() < .15:
            return f'({t})' + R.choice(['g8', 'g16', 'gs', 'gl', f'gb[{R.randrange(8)}]',
                                        f'gw[{R.randrange(8)}]'])
        if R.random() < .75:
            return f'({t})' + R.choice(same)[0]
        return self.const(t)

    def call(self, t, vs, depth, calls):
        R = self.R

        def a(q):
            return self.expr(q, vs, depth - 1, False, calls)
        return f'({t})' + R.choice([
            lambda: f'pa({a("u8")}, {a("u8")})',
            lambda: f'pb({a("u8")})',
            lambda: f'pc({a("u16")}, {a("u8")}, {a("u16")})',
            lambda: f'pd({a("u16")}, {a("u16")})',
            lambda: f'pe({a("u8")})',
            lambda: f'fp[{R.randrange(2)}]({a("u8")})',
            lambda: f'{R.choice(["qa", "sa", "(*qa)"])}({a("u8")}, {a("u8")})',
            lambda: f'{R.choice(["qc", "sc", "(*sc)"])}({a("u16")}, {a("u8")}, {a("u16")})',
            lambda: f'qd({a("u16")}, {a("u16")})',
            lambda: f'{R.choice(["qe", "(*qe)", "fe"])}({a("u8")})',
            lambda: f'{R.choice(["qw", "fw"])}({a("u16")}, {a("u32")})'])()

    def index(self, vs, n):
        """An index below n: a constant, or a variable with a mask."""
        R = self.R
        if R.random() < .45:
            return str(R.randrange(n))
        v = R.choice(vs)[0]
        return f'({v} & {3 if n >= 4 else 1})'

    def element(self, vs):
        """An lvalue: one element of an array or a member, and its type."""
        R = self.R
        if R.random() < .5:
            m = R.choice(list(ARRAYS))
            t, rows, cols, ptr = ARRAYS[m]
            i, j = self.index(vs, rows), self.index(vs, cols)
            if ptr and R.random() < .3:
                m = ptr
            return R.choice([f'{m}[{i}][{j}]', f'*({m}[{i}] + {j})', f'*(*({m} + {i}) + {j})',
                             f'(*({m} + {i}))[{j}]', f'*({j} + {m}[{i}])', f'*(&{m}[{i}][0] + {j})']), t
        i = self.index(vs, 3)
        s = R.choice([f'st[{i}].', f'sp[{i}].', f'(sp + {i})->', f'(*(st + {i})).', f'(&st[{i}])->'])
        k = R.random()
        if k < .3:
            j = self.index(vs, 4)
            return R.choice([f'{s}v[{j}]', f'*({s}v + {j})', f'*(&{s}v[0] + {j})']), 'u16'
        if k < .5:
            r, j = self.index(vs, 2), self.index(vs, 4)
            return R.choice([f'{s}t[{r}][{j}]', f'*({s}t[{r}] + {j})', f'*(*({s}t + {r}) + {j})']), 'u8'
        f, t = R.choice([('c', 'u8'), ('w', 'u16'), ('l', 'u32')])
        return s + f, t

    def field(self, vs):
        i = self.index(vs, 3)
        return self.R.choice([f'st[{i}].', f'(sp + {i})->']) + self.R.choice(FIELDS)

    def read(self, vs):
        """A value from the arrays and structs, a pointer difference, or a comparison
        that depends on how a bit-field is promoted."""
        R = self.R
        k = R.random()
        if k < .55:
            return f'({self.element(vs)[0]})'
        if k < .75:
            return self.field(vs)
        if k < .83:
            f = R.choice(['a', 'b', 'd', 'e'])
            return f'(st[{self.index(vs, 3)}].{f} - {R.choice([1, 5, 60, 900])} {R.choice(["<", ">=", ">"])} {R.choice([0, -2, 3])})'
        a, b, c, d = (self.index(vs, n) for n in (3, 4, 3, 4))
        return R.choice([
            f'(&gw[{b}] - &gw[{d}])',
            f'(&m16[{a}][{b}] - m16[{c}])',
            f'(m8[{a}] - &m8[{c}][{d}])',
            f'((st + {a}) - &st[{c}])',
            f'(&st[{a}].v[{b}] - st[{a}].v)',
            f'((m16[{a}] + {b}) - *m16)',
            f'(&ml[1][{b}] - &ml[0][{d}])'])

    def reg(self, vs, bits):
        """A register of the device: its lvalue and its first byte."""
        lv, i = self.R.choice(REGS[bits])
        if '%s' in lv:
            k = self.index(vs, 4 if bits == 8 else 2)
            return lv % k, i % k
        return lv, i

    def device(self, vs, v, t, p, ind):
        """A statement with accesses to the device. An expression has one read of a
        register, or a sum of two, as the order of the reads is not defined."""
        R = self.R
        bits = R.choice([8, 8, 8, 16, 16, 32])
        lv, i = self.reg(vs, bits)
        rd = f'RD{bits}({lv}, {i})'
        k = R.random()
        if k < .20:
            return f'{p}{v} = ({t}){rd};'
        if k < .28:
            return f'{p}{v} = ({t}){rd}; {v} = ({t}){rd};'
        if k < .36:
            return f'{p}{v} {R.choice(["+=", "^=", "|=", "-="])} ({t}){rd};'
        if k < .44:
            return f'{p}{v} = ({t})({rd} + {rd});'
        if k < .51:
            return f'{p}{R.choice(["", "(void)"])}{rd};'
        if k < .63:
            w = f'WR{bits}({lv}, {i}, {self.expr("u%d" % bits, vs, 1, False, False)});'
            return p + w + (' ' + w if R.random() < .4 else '')
        if k < .72 and bits < 32:
            op = R.choice(['+=', '-=', '^=', '|=', '&=', '<<=', '>>='])
            return f'{p}OP{bits}({lv}, {i}, {op}, {R.choice([1, 2, 3, 4])})'
        if k < .76:
            st = f'STEP{bits}({lv}, {i}, {R.choice(["++", "--"])})'
            return p + R.choice([f'{st};', f'{st}; {st};', f'{st}; {v} = ({t}){rd};',
                                 f'dstep(DPTR(da + 1, 5));', f'{v} = ({t})dtwice(DPTR(dwa, 10));'])
        if k < .80:
            return f'{p}if ({rd} {R.choice(["& 1", "< 90", "== 17", ">= 128"])}) {v} = ({t})({v} + 1); else note((u16){v});'
        if k < .88 and bits < 32:
            return p + R.choice([f'while ({rd} & {R.choice([1, 2, 3])}) ;', f'do {{ }} while (({rd} & 3) != 2);',
                                 f'for (;;) if (({rd} & 3) == 1) break;', f'while (!({rd} & 1)) {v}++;',
                                 f'while (({rd} & 3) != ({v} & 3)) ;'])
        j = R.randrange(3)
        return p + R.choice([f'{v} = ({t})dread(DPTR(da + {j}, 4 + {j}));', f'dwrite(DPTR(&da[{j}], 4 + {j}), (u8){v});',
                             f'{v} = ({t})dwait(DPTR(&dv, 0));', f'{v} = ({t})dwait(DPTR(da + {j}, 4 + {j}));'])

    def place(self, vs, table):
        lv, n = self.R.choice(table)
        return lv % self.index(vs, n) if n else lv

    def floats(self, vs, v, t, p, ind):
        R = self.R
        a, b, c = (self.place(vs, FLOAT_LV) for _ in range(3))
        n = R.choice(['u8', 's8', 's16', 'u16'])
        k = R.random()
        if k < .30:
            return f'{p}{a} = {R.choice(["", "", "(float)"])}({n}){v};'
        if k < .38:
            return f'{p}{a} = {R.choice(["(float)3", "(float)-7", "250", "0", "(float)0.5", "-1"])};'
        if k < .50:
            return f'{p}{a} = {b};'
        if k < .62:
            return f'{p}{a} = (float)FI({b} {R.choice(["+", "-"])} {c});'
        if k < .70:
            return f'{p}{a} = (float)FI({b} * (float){R.choice(["2", "0.5", "-1", "3"])});'
        if k < .76:
            return f'{p}{a} = (float)FI({b}); {a} {R.choice(["+=", "-="])} {R.choice([f"({n}){v}", "(float)2", "1"])}; {a} = (float)FI({a});'
        if k < .88:
            return f'{p}{v} = ({t})FI({a});'
        if k < .94:
            return f'{p}if ({a} {R.choice(["<", ">", "==", "!=", ">=", "<="])} {R.choice([b, "(float)10", f"({n}){v}"])}) {v} = ({t})({v} ^ 3);'
        return p + R.choice([f'{a} = (float)FI({R.choice(["fadd", "fqa"])}({b}, {c}));', f'{a} = fsel((u8){v}, {b}, {c});',
                             f'{a} = (float)FI(ffast({b}));', f'{a} = (float)FI(fadd({b}, (float)(s8){v}));'])

    def longlong(self, vs, v, t, p, ind):
        R = self.R
        a, b, c = (self.place(vs, LL_LV) for _ in range(3))
        n = R.choice(['u8', 's8', 's16', 'u16', 'u32'])
        k = R.random()
        if k < .22:
            return f'{p}{a} = ({n}){v};'
        if k < .30:
            return f'{p}{a} = {R.choice(["5", "0x123456789ULL", "-3", "1ULL << 40", "70000UL"])};'
        if k < .38:
            return f'{p}{a} = {b};'
        if k < .56:
            return f'{p}{a} = (u64){b} {R.choice(["+", "-", "^", "&", "|", "*"])} (u64){c};'
        if k < .68:
            return f'{p}{a} {R.choice(["+=", "-=", "^=", "|=", "&="])} ({n}){v};'
        if k < .76:
            return f'{p}{a} = (u64){b} {R.choice(["<<", ">>"])} {R.randrange(64)};'
        if k < .80:
            return f'{p}{R.choice(["++", "--"])}{a};'
        if k < .90:
            return f'{p}{v} = ({t})((u64){a} >> {R.randrange(64)});'
        if k < .95:
            return f'{p}if ((u64){a} {R.choice(["<", ">", "==", ">="])} (u64){R.choice([b, "1000", f"({n}){v}"])}) {v} = ({t})({v} + 5);'
        return p + R.choice([f'{a} = {R.choice(["qadd", "qqa"])}((u64){b}, (u16){v});', f'{v} = ({t})qmid((u64){a});'])

    def local(self, vs, v, t, p, ind):
        """A block with local arrays and structs, and operations on the first of each."""
        R = self.R
        names = R.sample(sorted(LOCALS), R.randrange(1, 3))
        L = [LOCALS[n][0] for n in names]
        total = [LOCALS[n][3] for n in names]
        for _ in range(R.randrange(2, 5)):
            _, lvs, et, _ = LOCALS[R.choice(names)]
            e = R.choice(lvs)
            k = R.random()
            if k < .55:
                L.append(f'{e} {R.choice(["=", "=", "+=", "-=", "^=", "|=", "&=", "*="])} {self.expr(et, vs, 1, False, False)};')
            elif k < .65:
                L.append(f'{e} {R.choice(["/=", "%="])} {R.choice([2, 3, 4, 7, 10, 100, 300])};')
            elif k < .75:
                L.append(f'{e} {R.choice(["<<=", ">>="])} {R.randrange(1, 7)};')
            elif k < .90:
                L.append(R.choice([f'({e})++;', f'--{e};', f'{v} = ({t})({e})--;', f'{v} = ({t})++{e};']))
            else:
                L.append(f'{v} = ({t}){e};')
        for part, table, first, use in (
                (self.floats, LOCALS_FLT, ['fla[0]', 'fl2[0][0]', 'fs[0].f', '(*fs).f', '*fla'], 'FI(%s)'),
                (self.longlong, LOCALS_LL, ['lqa[0]', 'sq2[0][0]', 'qs[0].q', '(*qs).q', '*lqa'], '(u16)%s')):
            if part in self.parts and R.random() < .5:
                L[:0] = list(table.values())
                for _ in range(R.randrange(1, 4)):
                    e = R.choice(first)
                    n = R.choice(['u8', 's8', 's16', 'u16'])
                    L.append(R.choice([f'{e} = ({n}){v};', f'{e} += ({n}){v};', f'{e}++;', f'--{e};', f'{e} -= 3;',
                                       f'{v} = ({t}){use % e};', part(vs, v, t, '', ind)]))
                total += [use % e for e in first[:3]]
        return f'{p}{{ {" ".join(L)} note((u16)({" + ".join(total)})); }}'

    def shape(self, vs, v, t, p, ind):
        """A statement on the arrays and structs, or one that needs a new scope."""
        R = self.R
        if self.parts and R.random() < .6:
            return R.choice(self.parts)(vs, v, t, p, ind)
        if R.random() < .15:
            return self.local(vs, v, t, p, ind)
        k = R.random()
        if k < .30:
            e, et = self.element(vs)
            op = R.choice(['=', '=', '+=', '-=', '^=', '|=', '&='])
            return f'{p}{e} {op} {self.expr(et, vs, 1, False, False)};'
        if k < .36:
            return f'{p}{R.choice(["++", "--"])}{self.element(vs)[0]};'
        if k < .56:
            f = self.field(vs)
            op = R.choice(['=', '+=', '-=', '*=', '/=', '%=', '^=', '|=', '&=', '>>=', '<<='])
            if op in ('>>=', '<<='):
                return f'{p}{f} {op} {R.randrange(1, 4)};'
            if op in ('/=', '%='):
                return f'{p}{f} {op} {R.choice([2, 3, 4, 5, 7, 8, 10, 100])};'
            return f'{p}{f} {op} {self.expr("u16", vs, 1, False, False)};'
        if k < .61:
            f = self.field(vs)
            return p + R.choice([f'{f}++;', f'--{f};'])
        if k < .67:
            i, j = R.sample(range(3), 2)
            return p + R.choice([f'st[{i}] = st[{j}];', f'*(sp + {i}) = *(st + {j});', f'bump(&st[{i}]);', f'bump(sp + {i});',
                                 f'{{ struct S one = st[{i}]; one.b ^= 5; one.v[2]++; bump(&one); st[{j}] = one; }}'])
        if k < .77:
            i, j = self.index(vs, 3), R.randrange(4)
            return p + R.choice([
                f'note(sum16(m16[{i}] + {j}, {4 - j}));', f'note(sum16(&m16[{i}][{j}], {4 - j}));',
                f'note(sum8(m8[{i}] + {j}, {5 - j}));', f'note(sum8(*(r8 + {i}), 5));',
                f'note(sum16(st[{i}].v + {j}, {4 - j}));', f'note(sum8(st[{i}].t[1], 4));',
                f'put16(m16[{i}] + {j}, (u16){v});', f'put16(&(sp + {i})->v[{j}], (u16){v});'])
        if k < .84:
            i, j = self.index(vs, 3), R.randrange(1, 4)
            return p + R.choice([
                f'{{ u16 *q = m16[{i}]; q += {j}; *q ^= (u16){v}; {v} = ({t})*--q; }}',
                f'{{ u8 *q = &m8[{i}][{j}]; {v} = ({t})*q++; *q = (u8){v}; }}',
                f'{{ u16 (*q)[4] = m16; q++; (*q)[{j}] += (u16){v}; {v} = ({t})**q; }}',
                f'{{ struct S *q = st; q += 1; q->v[{j}] = (u16){v}; {v} = ({t})(q - 1)->w; }}',
                f'p16 = &m16[{i}][{j}]; *p16 += (u16){v}; {v} = ({t})(p16 - m16[0]);'])
        if k < .92:
            n = R.choice([1, 2, 5, 60])
            return p + R.choice([
                f'{{ enum {{ g8 = {n}, kk }}; {v} = ({t})({v} + g8 + kk); }}',
                f'{{ u8 g8 = (u8){v}; {{ extern u8 g8; g8 ^= {n}; }} {v} = ({t})(g8 + 1); }}',
                f'{{ static u16 *const q = &m16[1][1] + 2; static u8 *const r = (u8 *)m16 + 3; {v} = ({t})(*q + *r); }}'])
        a, b = R.choice(vs)[0], R.choice(vs)[0]
        return p + R.choice([
            f'vp(vb, "%u %d", (unsigned)(u16){a}, (int)(s16){b}); vnote();',
            f'(*vp)(vb, "%x", (unsigned)(u16){a}); vnote();',
            f'gl = qw((u16){a}, gl);'])

    def expr(self, t, vs, depth, glob, calls):
        """An expression of type t. It never reads globals and calls a function
        together, since the order of those is not defined."""
        R = self.R
        r = R.random()
        if depth <= 0 or r < .22:
            return self.leaf(t, vs, glob)
        if calls and r < .36:
            return self.call(t, vs, depth, calls)
        u = UNSIGNED.get(t, t)

        def e(q):
            return self.expr(q, vs, depth - 1, glob, calls)
        op = R.choice(['+', '-', '*', '&', '|', '^', '+', '-', '&', '|', '^',
                       '<<', '>>', '/', '%', '?', '~', '!', 'cast'])
        if op in ('<<', '>>'):
            q = u if op == '<<' else t
            if q in ('s8', 's16'):
                q = u
            w = BITS[q]
            k = str(R.randrange(w)) if R.random() < .8 else f'({e("u8")} & {w-1})'
            return f'({t})({e(q)} {op} {k})'
        if op in ('/', '%') and R.random() < .5:
            return f'({t})({e(t)} {op} {R.choice(DIVISORS)})'
        if op in ('/', '%'):
            return f'({t})({e(u)} {op} (({u})({e(u)} | 1)))'
        if op == '?':
            q = R.choice(TYPES)
            return (f'({t})(({e(q)} {R.choice(["==", "!=", "<", ">", "<=", ">="])} {e(q)})'
                    f' ? {e(t)} : {e(t)})')
        if op == '~':
            return f'({t})(~{e(u)})'
        if op == '!':
            return f'({t})(!{e(R.choice(TYPES))})'
        if op == 'cast':
            return f'({t}){e(R.choice(TYPES))}'
        return f'({t})({e(u)} {op} {e(u)})'

    def small(self, v, t, vs):
        """Give a loop counter a new, small value just before its loop."""
        R = self.R
        k = R.choice(['&', '>>', '%', '-', '^', '=', '/', '|'])
        return {
            '&': f'{v} &= {R.choice([1, 3, 7, 15])};',
            '>>': f'{v} >>= {R.randrange(1, 12 if t == "u16" else 8)}; {v} &= 15;',
            '%': f'{v} %= {R.choice([3, 7, 10, 13])};',
            '-': f'{v} &= 7; {v} += 3;',
            '^': f'{v} ^= 5; {v} &= 15;',
            '=': f'{v} = {self.expr(t, vs, 1, True, False)}; {v} &= 7;',
            '/': f'{v} &= 63; {v} /= 5;',
            '|': f'{v} &= 8; {v} |= 3;',
        }[k]

    def store(self, v, vs):
        R = self.R
        return R.choice([
            f'g8 = (u8){v};',
            f'g16 = {self.expr("u16", vs, 2, False, False)};',
            f'gl = (u32){v};',
            f'gs = (s8){v};',
            f'gb[{self.expr("u8", vs, 1, False, False)} & 7] = (u8){v};',
            f'gw[{self.expr("u8", vs, 1, False, False)} & 7]'
            f' {R.choice(["=", "^=", "+="])} (u16){v};'])

    def loop(self, v, t, vs, ctrs, depth, ind):
        R = self.R
        p = '  ' * ind
        k = R.random()
        L = [p + self.small(v, t, vs)]
        if k < .55:
            L.append(p + f'while ({v}--) {{ B')
            L += self.block(vs, ctrs | {v}, depth - 1, ind + 1, True)
            L.append(p + '}')
            if R.random() < .35:
                L.append(p + f'note((u16){v});')
            if R.random() < .6:
                L.append(p + f'{v} = {self.const(t)};')
        elif k < .8:
            self.n_index += 1
            i = f'i{self.n_index}'
            L.append(p + f'{{ {R.choice(["u8", "u16"])} {i}; for ({i} = 0; {i} < {v}; {i}++) {{ B')
            L += self.block(vs + [(i, 'u8')], ctrs | {v, i}, depth - 1, ind + 1, True)
            L.append(p + '} }')
        else:
            L.append(p + 'do { B')
            L += self.block(vs, ctrs | {v}, depth - 1, ind + 1, True)
            L.append(p + f'}} while ({v} && --{v});')
        return L

    def block(self, vs, ctrs, depth, ind, in_loop):
        R = self.R
        L = []
        p = '  ' * ind
        for _ in range(R.randrange(2, 5 if in_loop else 7)):
            r = R.random()
            free = [v for v in vs if v[0] not in ctrs] or vs[:1]
            v, t = R.choice(free)
            if v in ctrs:
                continue
            if R.random() < .28:
                L.append(self.shape(vs, v, t, p, ind))
                continue
            if r < .26:
                L.append(f'{p}{v} = {self.expr(t, vs, 2, True, False)};')
            elif r < .36:
                L.append(f'{p}{v} = {self.expr(t, vs, 2, False, True)};')
            elif r < .50:
                L.append(f'{p}{v} = ({t}){R.choice(["get8()", "get8()", "gets8()", "get16()"])};')
            elif r < .60:
                L.append(p + R.choice(['ping();',
                                       f'note({self.expr("u16", vs, 1, False, True)});',
                                       f'note((u16){v});']))
            elif r < .68:
                L.append(p + self.store(v, vs))
            elif r < .74:
                L.append(p + f'{v} {R.choice(["+=", "-=", "^=", "&=", "|="])}'
                             f' {self.expr(UNSIGNED.get(t, t), vs, 1, True, False)};')
            elif r < .79:
                L.append(p + f'{v} {R.choice(["/=", "%="])}'
                             f' {R.choice(["", "", "-"]) if t[0] == "s" else ""}{R.choice(DIVISORS)};')
            elif r < .84 and depth > 0:
                q = R.choice(TYPES)
                L.append(p + f'if ({self.expr(q, vs, 1, True, False)}'
                             f' {R.choice(["==", "!=", "<", ">="])}'
                             f' {self.expr(q, vs, 1, True, False)}) {{')
                L += self.block(vs, ctrs, depth - 1, ind + 1, in_loop)
                if R.random() < .5:
                    L.append(p + '} else {')
                    L += self.block(vs, ctrs, depth - 1, ind + 1, in_loop)
                L.append(p + '}')
            elif depth > 0:
                c = [x for x in free if x[1] in ('u8', 'u16')]
                if c:
                    v, t = R.choice(c)
                    L += self.loop(v, t, vs, ctrs, depth, ind)
        return L

    def program(self):
        R = self.R
        out = [self.prelude]
        funcs = []
        for k in range(R.randrange(5, 9)):
            params = [(f'p{i}', R.choice(TYPES)) for i in range(R.randrange(0, 5))]
            local = [(f'v{i}', R.choice(TYPES)) for i in range(R.randrange(1, 5))]
            ret = R.choice(TYPES)
            vs = params + local
            self.n_index = 0
            args = ', '.join(t + ' ' + v for v, t in params) or 'void'
            out.append(f'{R.choice(["NI ", "NI ", "static ", ""])}{ret} f{k}({args})\n{{')
            for v, t in local:
                init = R.choice([f'({t}){params[0][0]}' if params else self.const(t),
                                 self.const(t), f'({t})get8()'])
                out.append(f'  {t} {v} = {init};')
            out += self.block(vs, set(), 2, 1, False)
            out.append(f'  return {self.expr(ret, vs, 1, False, False)};\n}}')
            funcs.append((f'f{k}', params))
        out.append(SHOW.replace('(u16)state()', f'(u16)({self.state})'))
        out.append('int main(void)\n{\n  setup();')
        for f, params in funcs:
            for _ in range(3):
                args = ', '.join(self.const(t) for v, t in params)
                out.append(f'  show("{f}", (u32){f}({args}));')
        out.append('  return 0;\n}\n')
        return '\n'.join(out)


def gen(seed):
    return Gen(seed).program()


if __name__ == '__main__':
    print(gen(int(sys.argv[1])))
