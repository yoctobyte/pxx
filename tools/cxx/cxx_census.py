"""cxx_census.py OUTDIR : which gcc builtins, traits, attributes and extensions
each C++17 libstdc++ header needs after preprocessing, exceptions/RTTI on and
off. Preprocesses with pxx (--dump-cpp) given g++'s predefined macros, and with
g++ -E as the oracle; reports pxx preprocessor failures separately."""
import os, re, subprocess, sys, collections

PXX = os.environ.get('PXX', os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'compiler', 'pascal26'))
OUT = sys.argv[1]
os.makedirs(OUT, exist_ok=True)
INC = ['-I/usr/include/c++/15', '-I/usr/include/x86_64-linux-gnu/c++/15',
       '-I/usr/include/c++/15/backward']
HEADERS = '''algorithm any array atomic bitset cassert cctype cerrno cfloat charconv
chrono cinttypes climits clocale cmath codecvt complex condition_variable csetjmp
csignal cstdarg cstddef cstdint cstdio cstdlib cstring ctime cwchar cwctype deque
exception execution filesystem forward_list fstream functional future
initializer_list iomanip ios iosfwd iostream istream iterator limits list locale
map memory memory_resource mutex new numeric optional ostream queue random ratio
regex scoped_allocator set shared_mutex sstream stack stdexcept streambuf string
string_view system_error thread tuple type_traits typeindex typeinfo
unordered_map unordered_set utility valarray variant vector'''.split()

MODES = {'eh': [], 'noeh': ['-fno-exceptions', '-fno-rtti']}
# C++ keywords that are gcc type-trait intrinsics or extensions
EXT_KW = {'__extension__', '__typeof__', '__typeof', '__decltype', '__alignof__',
          '__alignof', '__restrict', '__restrict__', '__inline', '__inline__',
          '__asm__', '__asm', '__volatile__', '__int128', '__float128', '__label__',
          '__null', '__complex__', '__real__', '__imag__', '_Complex', '__bf16',
          '_Float16', '_Float32', '_Float64', '_Float128', '__auto_type',
          '__underlying_type', '__remove_cv', '__remove_reference', '__remove_cvref',
          '__add_pointer', '__decay', '__type_pack_element', '__integer_pack',
          '__make_integer_seq', '__direct_bases', '__bases', '__has_unique_object_representations'}
ident = re.compile(r'[A-Za-z_][A-Za-z_0-9]*')


def predefs(mode):
    p = os.path.join(OUT, 'predef_%s.h' % mode)
    m = subprocess.run(['g++', '-std=c++17', '-dM', '-E', '-x', 'c++', '/dev/null'] + MODES[mode],
                       capture_output=True, text=True).stdout
    open(p, 'w').write(m)
    return p


marker = re.compile(r'^#\s*(?:line\s+)?\d+\s+"([^"]*)"')


def libstdcxx_only(src):
    """Keep only the lines that line markers attribute to libstdc++'s headers,
    so pxx's prelude and the C library headers (pxx crtl vs glibc) drop out."""
    keep, cur = [], ''
    for l in src.split('\n'):
        m = marker.match(l)
        if m:
            cur = m.group(1)
            continue
        if '/c++/15/' in cur and l.strip():
            keep.append(l)
    return '\n'.join(keep)


def scan(text):
    c = collections.Counter()
    for m in re.finditer(r'__attribute__\s*\(\(\s*([A-Za-z_]+)', text):
        c['attr:' + m.group(1).strip('_')] += 1
    for m in re.finditer(r'\[\[\s*(?:gnu::)?([A-Za-z_]+)', text):
        c['[[%s]]' % m.group(1)] += 1
    for w in ident.findall(text):
        if w.startswith('__builtin_'):
            c[w] += 1
        elif re.match(r'__(is|has)_[a-z_]+$', w) and not w.startswith('__is_') or False:
            c[w] += 1
        elif re.match(r'__is_[a-z_]+$', w) or re.match(r'__has_[a-z_]+$', w):
            c['trait?:' + w] += 1
        elif w in EXT_KW:
            c[w] += 1
    for m in re.finditer(r'\binline\s+namespace\b', text):
        c['inline namespace'] += 1
    for m in re.finditer(r'\bextern\s+template\b', text):
        c['extern template'] += 1
    return c


def main():
    rows = []
    for mode in MODES:
        pd = predefs(mode)
        for h in HEADERS:
            src = os.path.join(OUT, 'h_%s.cpp' % h)
            open(src, 'w').write('#include <%s>\n' % h)
            g = subprocess.run(['g++', '-std=c++17', '-E', src] + MODES[mode],
                               capture_output=True, text=True)
            # pxx sees .c so the C path preprocesses it; C++ semantics come from the predefs
            csrc = src[:-4] + '.c'
            os.replace(src, csrc)
            p = subprocess.run([PXX, '--dump-cpp', '-include', pd] + INC + [csrc],
                               capture_output=True, text=True)
            ptxt = libstdcxx_only(p.stdout)
            gtxt = libstdcxx_only(g.stdout)
            ok = p.returncode == 0 and len(ptxt) > 0
            gtok = len(ident.findall(gtxt))
            ptok = len(ident.findall(ptxt))
            err = '' if ok else ('rc=%d ' % p.returncode + (p.stderr.strip().splitlines() or ['?'])[0][:160])
            c = scan(gtxt)
            rows.append((mode, h, ok, gtok, ptok, err, c))
            open(os.path.join(OUT, '%s_%s.ii' % (mode, h)), 'w').write(ptxt if ok else '')
    # per-feature table
    feat = collections.defaultdict(lambda: {'eh': set(), 'noeh': set()})
    for mode, h, ok, gtok, ptok, err, c in rows:
        for k in c:
            feat[k][mode].add(h)
    with open(os.path.join(OUT, 'census.tsv'), 'w') as f:
        f.write('feature\tnheaders_eh\tnheaders_noeh\tonly_with_eh\theaders_noeh\n')
        for k, v in sorted(feat.items(), key=lambda kv: (-len(kv[1]['noeh']), -len(kv[1]['eh']), kv[0])):
            f.write('%s\t%d\t%d\t%s\t%s\n' % (k, len(v['eh']), len(v['noeh']),
                    ' '.join(sorted(v['eh'] - v['noeh'])), ' '.join(sorted(v['noeh']))))
    with open(os.path.join(OUT, 'pp.tsv'), 'w') as f:
        f.write('mode\theader\tpxx_ok\tgxx_idents\tpxx_idents\terror\n')
        for mode, h, ok, gtok, ptok, err, c in rows:
            f.write('%s\t%s\t%s\t%d\t%d\t%s\n' % (mode, h, ok, gtok, ptok, err))
    print('done', len(rows), 'rows;', sum(1 for r in rows if not r[2]), 'pxx pp failures;',
          sum(1 for r in rows if r[2] and r[3] != r[4]), 'ident-count mismatches')


main()
