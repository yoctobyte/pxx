#!/usr/bin/env python3
"""m16cmp.py OBJ32 OBJ16: does pxx's -m16 object say what the plain i386
object says? The 16-bit one is disassembled as i8086 and the other as i386
(binutils objdump); the instructions must match one for one, with branch
targets compared by instruction index, size suffixes and the data32/addr32
markers normalised, and a relocated call's displacement ignored. The last
line is "m16cmp: N differ". See test/c_i386_m16_object_is_code16gcc.c."""
import sys, re, subprocess
def dis(path, arch):
    out = subprocess.run(['objdump', '-d', '-r', '--no-show-raw-insn', '-M', 'suffix'] + (['-m', 'i8086'] if arch else []) + [path],
                         capture_output=True, text=True).stdout
    ins = []
    for l in out.split('\n'):
        m = re.match(r'\s+([0-9a-f]+):\t(.*)', l)
        if m:
            ins.append((int(m.group(1), 16), m.group(2).strip()))
        elif re.match(r'\s+[0-9a-f]+: R_386', l) and ins:
            a, t = ins[-1]
            ins[-1] = (a, t + ' @' + l.split()[1] + ' ' + l.split()[2])
    return ins
def norm(t, idx):
    t = re.sub(r'\s+', ' ', t)
    t = re.sub(r'<[^>]*>', '', t).strip()
    m = re.match(r'(j\w+|call\w*|loop\w*) (?:0x)?([0-9a-f]+)\s*$', t)
    if m and not '@' in t:
        tgt = int(m.group(2), 16)
        op = m.group(1)
        op = re.sub(r'^(call|jmp)[lw]$', r'\1', op)
        return op + ' #' + str(idx.get(tgt, 'X%x' % tgt))
    t = re.sub(r'^(call|jmp)[lw] ', r'\1 ', t)
    t = re.sub(r'\b(addr32|data32|data16|addr16) ', '', t)
    # relocated call/jmp: the displacement depends on the field
    if '@' in t:
        t = re.sub(r' (?:0x)?[0-9a-f]+\s+@', ' @', t)
    return t
a = dis(sys.argv[1], False); b = dis(sys.argv[2], True)
ia = {x[0]: i for i, x in enumerate(a)}; ib = {x[0]: i for i, x in enumerate(b)}
na = [norm(t, ia) for _, t in a]; nb = [norm(t, ib) for _, t in b]
bad = 0
for i in range(max(len(na), len(nb))):
    x = na[i] if i < len(na) else '<none>'; y = nb[i] if i < len(nb) else '<none>'
    if x != y:
        bad += 1
        if bad <= 12: print('%5d  %-44s | %s' % (i, x, y))
if len(na) < 10:
    bad += 1
    print('too few instructions to compare:', len(na))
print('m16cmp: %d differ' % bad)
