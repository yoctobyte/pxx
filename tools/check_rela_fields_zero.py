#!/usr/bin/env python3
"""check_rela_fields_zero.py OBJ: print how many x86-64 RELA relocations in
OBJ's allocated sections sit on a field that is not zero.

gas leaves every RELA field zero; GNU ld ignores the field, but GRUB's
grub-mkimage and module loader compute *field + A + S - P, so a pxx object
whose fields still held the baked displacement ran its calls into the wrong
place once GRUB loaded it. Prints a single number (0 when the object is
right) so a Makefile row can compare it with expect_same.sh.
"""
import struct
import sys

SIZES = {1: 8, 2: 4, 4: 4, 9: 4, 10: 4, 11: 4}   # 64 PC32 PLT32 GOTPCREL 32 32S

def main(path):
    d = open(path, 'rb').read()
    shoff, = struct.unpack_from('<Q', d, 0x28)
    shentsize, shnum = struct.unpack_from('<HH', d, 0x3a)
    secs = [struct.unpack_from('<IIQQQQIIQQ', d, shoff + i * shentsize) for i in range(shnum)]
    bad = 0
    for s in secs:
        if s[1] != 4:                      # SHT_RELA
            continue
        tgt = secs[s[7]]
        if tgt[1] == 8 or not (tgt[2] & 2):   # NOBITS, or not SHF_ALLOC (debug)
            continue
        for k in range(s[5] // 24):
            off, info, _ = struct.unpack_from('<QQq', d, s[4] + k * 24)
            n = SIZES.get(info & 0xffffffff, 0)
            if n and any(d[tgt[4] + off:tgt[4] + off + n]):
                bad += 1
    print(bad)

main(sys.argv[1])
