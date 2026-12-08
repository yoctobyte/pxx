"""cxx_intrinsics.py CENSUSDIR : split the census's candidate names into gcc
intrinsics (keywords g++ knows with no header) and libstdc++'s own names.
One g++ run per name, no header: an undeclared library name says
'was not declared'/'has not been declared'; an intrinsic does not."""
import subprocess, sys, os, csv, concurrent.futures as cf

D = sys.argv[1]
rows = list(csv.reader(open(os.path.join(D, 'census.tsv')), delimiter='\t'))
head, body = rows[0], rows[1:]


def name_of(f):
    return f.split(':', 1)[1] if f.startswith('trait?:') else f


KW = {'__extension__', '__typeof__', '__typeof', '__decltype', '__alignof__',
      '__alignof', '__restrict', '__restrict__', '__inline', '__inline__', '__asm__',
      '__asm', '__volatile__', '__int128', '__float128', '__label__', '__null',
      '__complex__', '__real__', '__imag__', '_Complex', '__bf16', '_Float16',
      '_Float32', '_Float64', '_Float128', '__auto_type'}


def probe(n):
    """True: g++ 15 knows it as a builtin or trait (__has_builtin answers yes),
    'kw' for an extension keyword, False: libstdc++'s own name."""
    if n in KW:
        return 'kw'
    if not n.startswith('__'):
        return None
    src = '#if __has_builtin(%s)\nint yes;\n#endif\n' % n
    r = subprocess.run(['g++', '-std=c++17', '-E', '-P', '-x', 'c++', '-'],
                       input=src, capture_output=True, text=True)
    return 'int yes' in r.stdout


cands = [name_of(r[0]) for r in body]
with cf.ThreadPoolExecutor(3) as ex:
    res = dict(zip(cands, ex.map(probe, cands)))
out = open(os.path.join(D, 'census2.tsv'), 'w')
out.write('kind\t' + '\t'.join(head) + '\n')
for r in body:
    n = name_of(r[0])
    k = res[n]
    if r[0].startswith('attr:') or r[0].startswith('[['):
        kind = 'attribute'
    elif r[0] in ('inline namespace', 'extern template'):
        kind = 'language'
    elif k is None:
        kind = 'other'
    elif k == 'kw':
        kind = 'keyword'
    elif k:
        kind = 'builtin' if n.startswith('__builtin_') else 'trait'
    else:
        continue   # libstdc++'s own helper: not a compiler requirement
    out.write(kind + '\t' + n + '\t' + '\t'.join(r[1:]) + '\n')
out.close()
print('kept', sum(1 for _ in open(os.path.join(D, 'census2.tsv'))) - 1, 'of', len(body))
