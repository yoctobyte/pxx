"""Random C programs, gcc against pxx, on several targets.

  tools/c_random_programs.py COMPILER OUTDIR SEED0 COUNT [targets] [options]
  UB=1 K=80 tools/c_random_programs.py compiler/pascal26 /tmp/z 1 10 x86,i386 -O0,-O2

Each file holds K small programs (default 40). A line is printed per file that
differs: target, option and the numbers of the first programs (@seed*1000+j).
UB=1 leaves out programs whose signed arithmetic overflows (gcc's checker);
pxx does not wrap those on 64-bit targets. Needs gcc -m32 and qemu.
Found five wrong-code bugs on its first day, 2026-12-30."""
import random, subprocess, sys, os
C, OUT, S0, N = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]), int(sys.argv[3]), int(sys.argv[4])
TG = (sys.argv[5] if len(sys.argv) > 5 else 'i386').split(',')
OP = (sys.argv[6] if len(sys.argv) > 6 else '-O0,-O2,-O3').split(',')
W = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ROOT = os.environ.get('PXX_HOME', W)
ENV = dict(os.environ, PXX_HOME=ROOT)
os.makedirs(OUT, exist_ok=True)
TYS = ['int', 'unsigned', 'short', 'unsigned short', 'signed char', 'unsigned char', 'long long', 'unsigned long long', 'int', 'int', 'unsigned']


class G:
    def __init__(s, seed):
        s.r = random.Random(seed)
        s.n = 0
        s.fuel = 0

    def name(s, p):
        s.n += 1
        return p + str(s.n)

    def lit(s):
        r = s.r
        return r.choice(['0', '1', '2', '3', '7', '-1', '31', '127', '128', '255', '-128', '65535', '0x7fffffff', '0x80000000u', '100000', '12345', '5ll', '0x100000000ll', str(r.randrange(-50, 50))])

    def lv(s, sc):
        r = s.r
        k = r.randrange(10)
        if k < 6 or not sc['arr']:
            return r.choice(sc['v'])
        if k < 8:
            a, m = r.choice(sc['arr'])
            return '%s[(%s) & %d]' % (a, s.ex(sc, 1), m)
        return r.choice(sc['fld'])

    def ex(s, sc, d):
        r = s.r
        k = r.randrange(16)
        if d <= 0 or k < 3:
            return r.choice([s.lit, lambda: r.choice(sc['v'] + sc['lp']), lambda: r.choice(sc['v'] + sc['lp'])])()
        if k == 3:
            return s.lv(sc)
        a = s.ex(sc, d - 1)
        b = s.ex(sc, d - 1)
        if k < 9:
            return '(%s %s %s)' % (a, r.choice(['+', '-', '*', '&', '|', '^', '+', '-']), b)
        if k == 9:
            return '(%s %s (%s & %d))' % (a, r.choice(['<<', '>>']), b, r.choice([7, 15, 31]))
        if k == 10:
            return '(%s %s ((%s & 15) + 1))' % (a, r.choice(['/', '%']), b)
        if k == 11:
            return '(%s %s %s)' % (a, r.choice(['<', '>', '<=', '>=', '==', '!=']), b)
        if k == 12:
            return '(%s %s %s)' % (a, r.choice(['&&', '||']), b)
        if k == 13:
            return '(%s ? %s : %s)' % (s.ex(sc, 1), a, b)
        if k == 14:
            return '(%s)(%s)' % (r.choice(TYS), a)
        return r.choice(['~', '-', '!']) + '(%s)' % a

    def block(s, sc, d, ind, loop):
        r = s.r
        o = []
        for _ in range(r.randrange(1, 5)):
            k = r.randrange(14)
            p = '  ' * ind
            if k == 0 and sc['fn']:
                f, c = r.choice(sc['fn'])
                o.append('%s%s = %s(%s);' % (p, r.choice(sc['v']), f, ', '.join(s.ex(sc, 1) for _ in range(c))))
            elif k < 4 or d <= 0:
                o.append('%s%s = %s;' % (p, s.lv(sc), s.ex(sc, 3)))
            elif k < 7:
                op = r.choice(['+=', '-=', '^=', '|=', '&=', '*='])
                o.append('%s%s %s %s;' % (p, s.lv(sc), op, s.ex(sc, 2)))
            elif k == 7:
                o.append('%s%s%s;' % (p, r.choice(sc['v']), r.choice(['++', '--'])))
            elif k < 10:
                o.append('%sif (%s) {' % (p, s.ex(sc, 2)))
                o += s.block(sc, d - 1, ind + 1, loop)
                if r.random() < .5:
                    o.append(p + '} else {')
                    o += s.block(sc, d - 1, ind + 1, loop)
                o.append(p + '}')
            elif k < 12:
                i = s.name('i')
                n = r.randrange(1, 9)
                form = r.randrange(4)
                sc2 = dict(sc, lp=sc['lp'] + [i])
                hd = ['for (int I = 0; I < N; I++) {', 'for (int I = N; I-- > 0; ) {', '{ int I = N; do {', '{ int I = 0; while (I < N) {'][form]
                o.append(p + hd.replace('I', i).replace('N', str(n)).replace('%snt' % i, 'int'))
                o += s.block(sc2, d - 1, ind + 1, form < 2)
                o.append(p + ['}', '}', '} while (--%s > 0); }' % i, '%s++; } }' % i][form])
            elif k == 12 and loop:
                o.append('%sif (%s) %s;' % (p, s.ex(sc, 2), r.choice(['break', 'continue'])))
            else:
                o.append('%sswitch ((%s) & 3) { case 0: %s = %s; break; case 1: %s += 3; case 2: %s ^= %s; break; default: %s--; }' % (
                    p, s.ex(sc, 2), r.choice(sc['v']), s.ex(sc, 2), r.choice(sc['v']), r.choice(sc['v']), s.ex(sc, 1), r.choice(sc['v'])))
        return o

    def prog(s, tag=''):
        r = s.r
        o = ['struct S { int a; short b; unsigned char c; long long d; unsigned e:5; int f:9; };', 'static int ga[8]; static unsigned char gb[4]; static long long gl[4]; static struct S gs; static unsigned gu;']
        fn = []
        for q in range(r.randrange(2, 5)):
            big = r.random() < .3
            f = 'f%d' % q
            ps = [(r.choice(TYS), 'p%d' % j) for j in range(r.randrange(0, 5))]
            vs = [(r.choice(TYS), 'v%d' % j) for j in range(r.randrange(1, 8 if big else 4))]
            sc = dict(v=[x for _, x in ps + vs] + ['gu'], lp=[], arr=[('ga', 7), ('gb', 3), ('gl', 3)] + ([('la', 7)] if big else []), fld=['gs.a', 'gs.b', 'gs.c', 'gs.d', 'gs.e', 'gs.f', 'q->a', 'q->d', 'q->b'], fn=list(fn))
            o.append('__attribute__((noinline)) static %s %s(%s) {' % (r.choice(TYS), f, ', '.join('%s %s' % x for x in ps) or 'void'))
            if big: o.append('  int la[8] = {%s};' % ', '.join(str(r.randrange(-99, 99)) for _ in range(8)))
            o.append('  struct S *q = &gs;')
            for t, v in vs:
                o.append('  %s %s = %s;' % (t, v, r.randrange(-300, 300)))
            o += s.block(sc, 3, 1, False)
            o.append('  return %s;' % s.ex(sc, 2))
            o.append('}')
            fn = fn + [(f, len(ps))]
        o.append('int main(void) { int i; printf("@TAG\\n");')
        o.append(' for (i = 0; i < 6; i++) {')
        for f, c in fn:
            o.append('  printf("%%lld\\n", (long long)%s(%s));' % (f, ', '.join(r.choice(['i', 'i * 77', '-i', str(r.randrange(-999, 999))]) for _ in range(c))))
        o.append('  printf("%d %d %u %lld %u %d %u %d %d\\n", gs.a, gs.b, gs.c, gs.d, gs.e, gs.f, gu, ga[i], gb[i & 3]); } return 0; }')
        return '\n'.join(o) + '\n'


def sh(a, t):
    try:
        r = subprocess.run(['timeout', '-k', '2', str(t)] + a, capture_output=True, env=ENV, cwd=OUT)
        return r.returncode, r.stdout, r.stderr
    except Exception as e:
        return 999, b'', str(e).encode()


K = int(os.environ.get('K', '40'))
bad = ran = skipped = total = 0


def where(a, b):
    a, b = a.decode(errors='replace').split('\n'), b.decode(errors='replace').split('\n')
    tag = '?'
    out = []
    for q in range(len(a)):
        if a[q][:1] == '@': tag = a[q]
        if q >= len(b) or a[q] != b[q]:
            if tag not in out: out.append(tag)
            if q >= len(b): break
    return ' '.join(out[:6])


for seed in range(S0, S0 + N):
    c = '%s/z%d.c' % (OUT, seed)
    import re
    parts = []
    for j in range(K):
        g = G(seed * 1000 + j).prog().replace('TAG', str(seed * 1000 + j)).replace('int main(void)', 'static void run(void)').replace('return 0; }', '}')
        parts.append(re.sub(r'\b(f\d|S|ga|gb|gl|gs|gu|run)\b', lambda m: m.group(1) + '_%d' % j if m.group(1) != 'f5' else 'f5', g))
    live = list(range(K))
    for turn in range(4):
        txt = '#include <stdio.h>\n'
        first = []
        for j in live:
            first.append((txt.count('\n') + 1, j))
            txt += parts[j] + '\n'
        open(c, 'w').write(txt + 'int main(void) { ' + ' '.join('run_%d();' % j for j in live) + ' return 0; }\n')
        if not os.environ.get('UB'):
            break
        _, _, ew = sh(['gcc', '-Woverflow', '-O0', '-fsanitize=signed-integer-overflow', c, '-o', '%s/z%d.u' % (OUT, S0)], 60)
        _, _, er = sh(['%s/z%d.u' % (OUT, S0)], 10)
        ub = set()
        for l in ew.decode(errors='replace').split('\n'):
            if 'integer overflow in expression' in l:     # a constant: not checked at run time
                ln = int(l.split(':')[1])
                ub.add([j for f, j in first if f <= ln][-1])
        for l in er.decode(errors='replace').split('\n'):
            if 'runtime error' in l:
                ln = int(l.split(':')[1])
                ub.add([j for f, j in first if f <= ln][-1])
        if not ub:
            break
        live = [j for j in live if j not in ub]
    total += len(live)
    x = '%s/z%d' % (OUT, S0)
    if sh(['gcc', '-m32', '-w', '-fwrapv', '-O1', '-msse2', c, '-o', x + '.g'], 60)[0]:
        skipped += 1
        continue
    rc, want, _ = sh([x + '.g'], 5)
    rc2, want2, _ = (0, want, b'')
    if sh(['gcc', '-m32', '-w', '-fwrapv', '-O0', c, '-o', x + '.g0'], 60)[0] == 0:
        rc2, want2, _ = sh([x + '.g0'], 5)
    if rc or rc2 or want != want2:     # too slow, or the order of evaluation shows
        skipped += 1
        continue
    ran += 1
    res = []
    for t in TG:
        for o in OP:
            a = [C] + ([] if t == 'x86' else ['--target=' + t]) + (['--platform=posix'] if t in ('riscv32', 'xtensa') else []) + (['--xtensa-soft-mulhigh'] if t == 'xtensa' else []) + [o, c, x + '.x']
            r, so, se = sh(a, 60)
            if r:
                res.append('%s%s: compile %s' % (t, o, (so + se).decode(errors='replace')[:140]))
                continue
            r, so, se = sh([x + '.x'] if t in ('x86', 'i386') else [W + '/tools/run_target.sh', t, x + '.x'], 20)
            if r or so != want:
                res.append('%s%s: rc %d %s' % (t, o, r, where(want, so)))
    if res:
        bad += 1
        print(seed, '; '.join(res), flush=True)
print('programs', total, 'ran', ran, 'skipped', skipped, 'bad', bad, flush=True)
