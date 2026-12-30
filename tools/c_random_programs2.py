"""Random C programs, fourth kind: varargs, __int128, unions, bit-fields, switch/goto, VLAs, printf.
c_random_programs2.py COMPILER OUT SEED0 COUNT [targets] [opts]; env K, PXX_HOME"""
import random, subprocess, sys, os
C, OUT, S0, N = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]), int(sys.argv[3]), int(sys.argv[4])
TG = (sys.argv[5] if len(sys.argv) > 5 else 'x86').split(','); OP = (sys.argv[6] if len(sys.argv) > 6 else '-O0,-O2').split(',')
W = os.environ['PXX_HOME']; ENV = dict(os.environ); os.makedirs(OUT, exist_ok=True); K = int(os.environ.get('K', '20'))
I128 = all(t == 'x86' or t == 'aarch64' for t in TG)
U = ['unsigned char', 'unsigned short', 'unsigned', 'unsigned long long']; I = ['signed char', 'short', 'int', 'long long']
HEAD = '''#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>
#define N __attribute__((noinline)) static
typedef unsigned long long ull; typedef long long ll;
struct P { int a, b; }; struct Q { ll x; double d; short s; }; struct R { char c[3]; }; struct F2 { float a, b; };
N ll va(int n, const char *f, ...) {
  va_list ap, aq; ll r = 0; va_start(ap, f); va_copy(aq, ap);
  for (int k = 0; k < 2; k++) {
    for (const char *p = f; *p; p++) switch (*p) {
      case 'i': r = r * 3 + (k ? va_arg(aq, int) : va_arg(ap, int)); break;
      case 'l': r = r * 5 + (ll)((ull)(k ? va_arg(aq, ll) : va_arg(ap, ll)) % 100003); break;
      case 'd': r = r * 7 + (ll)((k ? va_arg(aq, double) : va_arg(ap, double)) * 8); break;
      case 's': r += strlen(k ? va_arg(aq, char *) : va_arg(ap, char *)); break;
      case 'P': { struct P v = k ? va_arg(aq, struct P) : va_arg(ap, struct P); r = r * 3 + v.a - v.b; break; }
      case 'Q': { struct Q v = k ? va_arg(aq, struct Q) : va_arg(ap, struct Q); r = r * 3 + v.x + (ll)v.d - v.s; break; }
      case 'R': { struct R v = k ? va_arg(aq, struct R) : va_arg(ap, struct R); r = r * 3 + v.c[0] * v.c[2] + v.c[1]; break; }
      case 'F': { struct F2 v = k ? va_arg(aq, struct F2) : va_arg(ap, struct F2); r = r * 3 + (ll)(v.a * 4) - (ll)(v.b * 2); break; }
    }
    r %= 1000000007;
  }
  va_end(ap); va_end(aq); return r + n;
}
'''
if I128: HEAD += '''typedef __int128 s128; typedef unsigned __int128 u128;
N void p128(u128 v) { printf("%llx:%llx\\n", (ull)(v >> 64), (ull)v); }
'''


class G:
    def __init__(s, seed, j): s.r = random.Random(seed); s.j = j; s.n = 0
    def nm(s, p): s.n += 1; return '%s%d_%d' % (p, s.n, s.j)
    def ue(s, vs, d=0):
        "an unsigned long long expression without undefined behaviour"
        r = s.r; k = r.randrange(12)
        if d > 3 or k < 3: return r.choice(vs + ['%dull' % r.randrange(1000), '%#xull' % r.getrandbits(r.choice([8, 16, 32, 33, 64]))])
        a = s.ue(vs, d + 1); b = s.ue(vs, d + 1)
        if k < 6: return '(%s %s %s)' % (a, r.choice(['+', '-', '*', '^', '&', '|']), b)
        if k == 6: return '(%s %s (%s & 63))' % (a, r.choice(['<<', '>>']), b)
        if k == 7: return '(%s %s (%s | 1))' % (a, r.choice(['/', '%']), b)
        if k == 8: return '(ull)(%s)%s' % (r.choice(U + ['signed char', 'short', 'int']), a) if r.random() < .5 else '(ull)(%s %s %s)' % (a, r.choice(['<', '>', '==', '!=', '<=', '>=']), b)
        if k == 9: return '(%s ? %s : %s)' % (a, b, s.ue(vs, d + 1))
        if k == 10: return '(ull)((ll)%s >> (%s & 63))' % (a, b)
        return '(%s%s)' % (r.choice(['~', '-', '(ull)!']), a)
    def u128(s, vs, d=0):
        r = s.r; k = r.randrange(11)
        if d > 3 or k < 3: return r.choice(vs + ['(u128)%#xull' % r.getrandbits(64), '((u128)%#xull << 64 | %#xull)' % (r.getrandbits(64), r.getrandbits(64)), '(u128)%d' % r.randrange(100)])
        a = s.u128(vs, d + 1); b = s.u128(vs, d + 1)
        if k < 6: return '(%s %s %s)' % (a, r.choice(['+', '-', '*', '^', '&', '|']), b)
        if k == 6: return '(%s %s (int)(%s & 127))' % (a, r.choice(['<<', '>>']), b)
        if k == 7: return '(%s %s (%s | 1))' % (a, r.choice(['/', '%']), b)
        if k == 8: return '(u128)((s128)%s >> (int)(%s & 127))' % (a, b)
        if k == 9: return '(%s %s %s ? %s : %s)' % (a, r.choice(['<', '>', '==', '>=']), b, b, a)
        return r.choice(['(u128)(s128)(ll)%s', '(u128)(ull)%s', '(~%s)', '(-%s)', '(u128)(int)%s', '(u128)((s128)%s < 0)']) % a
    def f_int(s):
        r = s.r; n = s.nm('f'); vs = ['a', 'b', '(ull)c', '(ull)d']; t1 = r.choice(U + I); t2 = r.choice(U + I)
        o = 'N ull %s(ull a, ull b, %s c, %s d) {\n' % (n, t1, t2)
        for i in range(r.randrange(1, 5)): o += '  %s v%d = %s; ' % (r.choice(U + I), i, s.ue(vs)); vs.append('(ull)v%d' % i); o += '\n'
        for i in range(r.randrange(1, 4)):
            v = r.choice(['a', 'b', 'v0']); k = r.randrange(4)
            if k == 0: o += '  for (int i = 0; i < %d; i++) { %s %s= %s; }\n' % (r.randrange(1, 9), v, r.choice(['+', '^', '-', '*']), s.ue(vs + ['(ull)i']))
            elif k == 1: o += '  if (%s) %s = %s; else %s ^= %s;\n' % (s.ue(vs), v, s.ue(vs), r.choice(['a', 'b']), s.ue(vs))
            elif k == 2:
                lo = r.choice([0, 0, -3, 100, 250]); o += '  switch ((int)(%s %% %d) + %d) {\n' % (s.ue(vs), r.choice([5, 9, 300]), lo)
                cs = r.sample(range(12), r.randrange(2, 9))
                for q in cs: o += '    case %d:%s a += %d; %s\n' % (lo + q * r.choice([1]), ' case %d ... %d:' % (lo + 20 + q * 5, lo + 22 + q * 5) if r.random() < .3 else '', r.randrange(100), r.choice(['break;', 'break;', '', 'b ^= a;', 'goto out%d;' % i]))
                o += '    %s\n  }\n  b++;\n  out%d: ;\n' % (r.choice(['default: b += 77;', 'default: ;']), i)
            else: o += '  { ull t[%d]; for (int i = 0; i < %d; i++) t[i] = %s; for (int i = 0; i < %d; i++) a ^= t[(i * 3) %% %d] + i; }\n' % ((q := r.randrange(1, 8)), q, s.ue(vs + ['(ull)i']), q, q)
        o += '  return a * 3 + b + %s;\n}\n' % s.ue(vs)
        for _ in range(3): s.m.append('printf("%%llx\\n", %s(%#xull, %#xull, (%s)%d, (%s)%d));' % (n, r.getrandbits(r.choice([4, 32, 64])), r.getrandbits(r.choice([4, 31, 64])), t1, r.randrange(-300, 70000), t2, r.randrange(-300, 70000)))
        return o
    def f_128(s):
        r = s.r; n = s.nm('g'); vs = ['a', 'b']
        o = 'N u128 %s(int z, u128 a, ull y, u128 b) {\n' % n
        for i in range(r.randrange(1, 4)): o += '  u128 v%d = %s;\n' % (i, s.u128(vs + ['(u128)y', '(u128)z'])); vs.append('v%d' % i)
        o += '  for (int i = 0; i < %d; i++) a %s= %s;\n  if ((s128)a < (s128)b) b++;\n  return a - %s;\n}\n' % (r.randrange(1, 5), r.choice('+^-*'), s.u128(vs), s.u128(vs))
        for _ in range(3): s.m.append('p128(%s(%d, (u128)%#xull << %d, %#xull, (u128)%#xull * %d));' % (n, r.randrange(-9, 9), r.getrandbits(64), r.randrange(0, 128), r.getrandbits(64), r.getrandbits(64), r.randrange(1, 99999)))
        return o
    def f_bits(s):
        r = s.r; n = s.nm('B'); f = []; pk = r.random() < .25; m32 = 'i386' in TG
        o = 'struct %s {' % n
        for i in range(r.randrange(2, 8)):
            t = r.choice(['unsigned', 'int', 'unsigned long long', 'long long', 'unsigned char', 'signed char', 'unsigned short', 'short'])
            mx = {'unsigned': 32, 'int': 32, 'unsigned long long': 64, 'long long': 64, 'unsigned char': 8, 'signed char': 8, 'unsigned short': 16, 'short': 16}[t]; w = r.randrange(1, mx + 1)
            if pk and w > 57: w -= 10
            if m32 and mx == 64: t = 'unsigned'; w = min(w, 32)
            if r.random() < .12: o += ' %s :0;' % t
            if r.random() < .15: o += ' %s p%d;' % (r.choice(['char', 'short', 'int']), i)
            o += ' %s m%d:%d;' % (t, i, w); f.append('m%d' % i)
        o += ' }%s;\n' % (' __attribute__((packed))' if pk else '')
        fn = s.nm('h'); o += 'N ull %s(struct %s *p, ull a, ull b) {\n  struct %s v = *p; ull r = 0;\n' % (fn, n, n)
        for _ in range(r.randrange(2, 9)):
            x = r.choice(f); y = r.choice(f); q = r.choice(['p->', 'v.'])
            o += '  ' + r.choice(['%s%s = %s;' % (q, x, s.ue(['a', 'b'])), '%s%s += (unsigned char)b;' % (q, x) if 0 else '%s%s ^= (ull)%s;' % (q, x, 'p->' + y), '%s%s++;' % (q, x) if 0 else 'r = r * 31 + (ull)%s%s;' % (q, x), 'if (%s%s > %s) r += %d;' % (q, x, 'v.' + y, r.randrange(99)), 'r += (ull)(%s%s = (int)(a & 0x7fff));' % (q, x), 'r ^= (ull)(%s%s >> 1);' % (q, x)]) + '\n'
        o += '  ' + ' '.join('r = r * 17 + (ull)p->%s;' % x for x in f) + ' return r + sizeof(v);\n}\n'
        s.m.append('{ struct %s x; memset(&x, 0, sizeof x); printf("%%llx\\n", %s(&x, %#xull, %#xull)); unsigned h = 0; for (unsigned i = 0; i < sizeof x; i++) h = h * 33 + ((unsigned char *)&x)[i]; printf("%%x\\n", h); }' % (n, fn, r.getrandbits(64), r.getrandbits(40)))
        return o
    def f_misc(s):
        r = s.r; n = s.nm('k'); k = r.randrange(4)
        if k == 0:
            o = 'N ll %s(int n) { ll t = 0; for (int q = 1; q <= n; q++) { int a[q][%d]; %s b[q + 1]; for (int i = 0; i < q; i++) for (int j = 0; j < %d; j++) a[i][j] = i * 7 + j; b[q] = q; t += a[q - 1][%d] + b[q] + sizeof a / 4 + sizeof b; if (q == %d) continue; t ^= a[q / 2][0]; } return t; }\n' % (n, (d := r.randrange(1, 5)), r.choice(['char', 'll', 'short']), d, r.randrange(d), r.randrange(6))
            s.m.append('printf("%%lld\\n", %s(%d));' % (n, r.randrange(1, 12)))
        elif k == 1:
            o = 'union %s { ull u; int i[2]; unsigned char c[8]; float f; short s[4]; };\nN ull %s_f(union %s x, int q) { x.c[q & 7] ^= 0x5a; x.s[q & 3] += q; union %s y = x; y.i[1] -= x.i[0] & 0xffff; return y.u ^ x.u; }\n' % (n, n, n, n)
            for _ in range(3): s.m.append('printf("%%llx\\n", %s_f((union %s){ .u = %#xull }, %d));' % (n, n, r.getrandbits(64) & 0x3fffffff3fffffff, r.randrange(30)))
        elif k == 2:
            o = 'N int %s(char *o, int z, const char *q) {\n  int n = 0;\n' % n
            for _ in range(r.randrange(2, 7)):
                fl = ''.join(x for x in '-0+ #' if r.random() < .25); w = r.choice(['', '', str(r.randrange(1, 20))]); p = r.choice(['', '', '.%d' % r.randrange(0, 12)])
                c = r.choice('dxXuocsfgeE'); L = ''
                if c in 'dxXuo': L = r.choice(['', 'll', 'h', 'hh'])
                if c in 'du' : fl = fl.replace('#', '')
                if c in 'cs': fl = '-' if '-' in fl else ''; p = '' if c == 'c' else p
                if c in 'xXuo': fl = fl.replace('+', '').replace(' ', '')
                if '-' in fl: fl = fl.replace('0', '')
                if '+' in fl: fl = fl.replace(' ', '')
                if p and c in 'dxXuo': fl = fl.replace('0', '')
                a = 'q' if c == 's' else "'%s'" % r.choice('azQ') if c == 'c' else r.choice(['z * 1.5', '%r' % round(r.uniform(-1e4, 1e4), r.randrange(6)), '0.0', '1e%d' % r.randrange(-9, 15), '1.0 / 3']) if c in 'fgeE' else '(ll)z * %d' % r.getrandbits(40) if L == 'll' else 'z * %d' % r.randrange(-900, 900)
                o += '  n += sprintf(o + n, "[%%%s%s%s%s%s]", %s);\n' % (fl, w, p, L, c, a)
            o += '  return n;\n}\n'; s.m.append('{ char o[2000]; int z = %s(o, %d, "%s"); printf("%%d %%s\\n", z, o); }' % (n, r.randrange(-99, 9999), r.choice(['', 'a', 'hello world'])))
        else:
            o = 'N int %s(int n) { static int c = %d; static struct P t[3] = {{1, 2}, {3}}; if (n <= 0) return c += t[c & 1].a; t[n %% 3].a += n; c ^= t[(n + 1) %% 3].b; return %s(n - %d) + t[n %% 3].a; }\n' % (n, r.randrange(100), n, r.randrange(1, 4))
            s.m.append('printf("%%d %%d\\n", %s(%d), 0);' % (n, r.randrange(20))); s.m.append('printf("%%d\\n", %s(%d));' % (n, r.randrange(20)))
        return o
    def f_va(s):
        r = s.r; f = ''; a = []
        for _ in range(r.randrange(0, 14)):
            c = r.choice('iildddsPQRF'); f += c
            a.append({'i': lambda: r.choice([str(r.randrange(-999, 999)), "'x'", '(short)%d' % r.randrange(-99, 99), '(unsigned char)200']), 'l': lambda: '%dll' % (r.getrandbits(62) - 2**61), 'd': lambda: r.choice(['%d.5' % r.randrange(-99, 99), '%d.25f' % r.randrange(99)]), 's': lambda: '"%s"' % ('z' * r.randrange(9)),
                'P': lambda: '(struct P){%d, %d}' % (r.randrange(-99, 99), r.randrange(99)), 'Q': lambda: '(struct Q){%d, %d.5, %d}' % (r.randrange(-99, 99), r.randrange(99), r.randrange(-99, 99)), 'R': lambda: '(struct R){{%d, %d, %d}}' % tuple(r.randrange(99) for _ in range(3)), 'F': lambda: '(struct F2){%d.5f, %d.25f}' % (r.randrange(99), r.randrange(99))}[c]())
        s.m.append('printf("%%lld\\n", va(%s));' % ', '.join([str(r.randrange(9)), '"%s"' % f] + a)); return ''
    def prog(s):
        s.m = []; ks = [s.f_int, s.f_int, s.f_bits, s.f_misc, s.f_misc, s.f_va, s.f_va] + ([s.f_128, s.f_128] if I128 else [])
        o = ''.join(s.r.choice(ks)() for _ in range(s.r.randrange(2, 6)))
        return o + 'static void run_%d(void) {\n  puts("@%d");\n  %s\n}\n' % (s.j, s.j, '\n  '.join(s.m))


def sh(a, t):
    try:
        r = subprocess.run(['timeout', '-k', '2', str(t)] + a, capture_output=True, env=ENV); return r.returncode, r.stdout, r.stderr
    except Exception as e: return 999, b'', str(e).encode()


bad = skip = 0
for seed in range(S0, S0 + N):
    c = '%s/y%d.c' % (OUT, seed); x = '%s/y%d' % (OUT, S0)
    open(c, 'w').write(HEAD + '\n'.join(G(seed * 1000 + j, j).prog() for j in range(K)) + 'int main(void) { setvbuf(stdout, 0, _IOLBF, 0);' + ' '.join('run_%d();' % j for j in range(K)) + ' return 0; }\n')
    w = []; e = b''
    for q in (['-O0'], ['-O2']):
        rc, _, e = sh(['gcc', '-std=gnu17', '-w', '-fwrapv', '-fno-strict-aliasing'] + q + [c, '-o', x + '.g'], 100)
        if rc: break
        w.append(sh([x + '.g'], 10)[1])
    if len(w) < 2 or w[0] != w[1]: skip += 1; print(seed, 'skipped', ' '.join(l for l in e.decode(errors='replace').splitlines() if 'error' in l)[:300] if len(w) < 2 else 'gcc differs', flush=True); continue
    for t in TG:
        for o in OP:
            a = [C, o] + ([] if t == 'x86' else ['--target=' + t] + (['--platform=posix'] if t in ('riscv32', 'xtensa') else []) + (['--xtensa-soft-mulhigh'] if t == 'xtensa' else [])) + [c, x + '.x']
            rc, so, se = sh(a, 100)
            if rc: bad += 1; print(seed, t, o, 'compile', ' '.join(l for l in (so + se).decode(errors='replace').splitlines() if 'rror' in l)[:220], flush=True); continue
            rc, so, se = sh([x + '.x'] if t in ('x86', 'i386') else [W + '/tools/run_target.sh', t, x + '.x'], 60)
            if so != w[0]:
                bad += 1; A, B = w[0].decode(errors='replace').split('\n'), so.decode(errors='replace').split('\n'); tag = ''; d = []
                for i in range(len(A)):
                    if A[i][:1] == '@': tag = A[i]
                    if i >= len(B) or A[i] != B[i]: d.append((tag, A[i][:70], B[i][:70] if i < len(B) else None))
                    if i >= len(B): break
                print(seed, t, o, 'rc', rc, len(d), d[:2], flush=True)
print('files', N, 'skipped', skip, 'bad', bad, flush=True)
