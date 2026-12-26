# got_check.py SO: the GOT-relative fields of test/gas_gotoff_i386.s, linked
# into SO, hold what i386 PIC code needs: GOTPC = GOT - the instruction,
# GOTOFF = the symbol - GOT. Prints one line; "ok" when all hold.
# feature-nodisx-linux-recipe
import struct, subprocess, sys
f = sys.argv[1]
def sec(n):
    for l in subprocess.run(['readelf', '-SW', f], capture_output=True, text=True).stdout.splitlines():
        p = l.replace('[ ', '[').split()
        if len(p) > 5 and p[1] == n:
            return int(p[3], 16), int(p[4], 16)
    sys.exit('no ' + n)
t, to = sec('.text'); g, _ = sec('.got'); d, _ = sec('.data')
txt = open(f, 'rb').read()[to:to + 0x30]
i = lambda o: struct.unpack('<i', txt[o:o + 4])[0]
checks = [i(7) == g - (t + 5), i(0x11) == g - (t + 0x10), i(0x17) == g + 4 - (t + 0x15),
          i(0x1d) == d - g, i(0x23) == d + 8 - g, i(0x2a) == d + 12 - g]
print('ok' if all(checks) else 'wrong: ' + ' '.join(str(c) for c in checks))
