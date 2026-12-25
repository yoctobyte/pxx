#!/usr/bin/env python3
"""List scalar locals of the compiler that may be read before they are set.

pxx does not warn about this, and such a read makes the output depend on what
the stack held (bug-c-siblings-after-an-inline-function-pointer-...). FPC's data
flow analysis (-Oodfa) does warn; this runs it (about 40 s) and drops globals,
arrays and managed types, which it reports without cause. What is left still
holds false alarms: two tests on the same condition, one that sets and one that
reads.   usage: tools/uninit_locals.py [WORKDIR]
"""
import os, re, subprocess, sys, tempfile

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
work = sys.argv[1] if len(sys.argv) > 1 else tempfile.mkdtemp(prefix='uninit')
os.makedirs(work, exist_ok=True)
log = subprocess.run(['fpc', '-Mobjfpc', '-Sh', '-O2', '-Oodfa', '-vew', '-FU' + work,
                      '-o' + os.path.join(work, 'out'), 'compiler/compiler.pas'],
                     cwd=root, capture_output=True, text=True, errors='replace').stdout
src, seen, n = {}, set(), 0
for line in log.split('\n'):
    m = re.match(r'(\S+)\((\d+),\d+\) Warning: Local variable "(\w+)" does not seem', line)
    if not m or m.groups() in seen:
        continue
    seen.add(m.groups())
    f, ln, v = m.group(1), int(m.group(2)), m.group(3)
    if f not in src:
        p = os.path.join(root, 'compiler', f)
        src[f] = open(p, errors='replace').read().split('\n') if os.path.exists(p) else []
    text, kind = src[f], '?'
    for k in range(min(ln, len(text)) - 1, -1, -1):
        d = re.match(r'\s{0,8}(?:var\s+)?(?:.*;\s*)?[\w, ]*\b%s\b[\w, ]*:\s*([\w\[]+)' % v, text[k], re.I)
        if d and ':=' not in text[k]:
            kind = d.group(1)
            break
    if kind.lower().startswith('array'):
        continue
    n += 1
    print('%s:%d: %s: %s | %s' % (f, ln, v, kind, text[ln - 1].strip()[:80] if ln <= len(text) else ''))
print('%d candidates' % n)
