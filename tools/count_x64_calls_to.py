#!/usr/bin/env python3
"""Count direct calls to a named routine in an x86-64 pxx executable.

    tools/count_x64_calls_to.py <exe> <name>

Reads <exe>.map (pxx writes it beside every executable) for the routine's
address, maps the ELF64 PT_LOAD segments, and counts `call rel32` (E8)
instructions whose target is that address. No disassembler needed. A data
byte E8 followed by exactly that displacement would count too; for a
5-byte pattern naming one address that is not a practical risk.

Written for bug-o-nothing-asserts-that-o2-actually-uses-the-static-literal-handle:
an -O2 pass whose absence leaves every output correct can only be guarded on
the emission, by counting the call it exists to remove.
"""
import struct, sys


def main():
    if len(sys.argv) != 3:
        print(__doc__.strip().split('\n')[2].strip())
        return 2
    exe, name = sys.argv[1], sys.argv[2]
    target = None
    for line in open(exe + '.map'):
        parts = line.split()
        if len(parts) >= 2 and parts[-1] == name and parts[0].startswith('0x'):
            target = int(parts[0], 16)
            break
    if target is None:
        print('0')   # not linked at all: no call can reach it
        return 0
    data = open(exe, 'rb').read()
    if data[:4] != b'\x7fELF' or data[4] != 2:
        print('not an ELF64 executable: ' + exe, file=sys.stderr)
        return 2
    phoff, = struct.unpack_from('<Q', data, 0x20)
    phentsize, phnum = struct.unpack_from('<HH', data, 0x36)
    count = 0
    for i in range(phnum):
        typ, flags, off, vaddr, paddr, filesz = struct.unpack_from('<IIQQQQ', data, phoff + i * phentsize)
        if typ != 1 or not (flags & 1):   # PT_LOAD, executable
            continue
        seg = data[off:off + filesz]
        j = seg.find(b'\xe8')
        while j >= 0:
            if j + 5 <= len(seg):
                rel, = struct.unpack_from('<i', seg, j + 1)
                if vaddr + j + 5 + rel == target:
                    count += 1
            j = seg.find(b'\xe8', j + 1)
    print(count)
    return 0


if __name__ == '__main__':
    sys.exit(main())
