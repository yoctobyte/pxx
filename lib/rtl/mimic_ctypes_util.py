# SPDX-License-Identifier: 0BSD
# ctypes.util: the file name of a shared library, from the loader's cache.
import os
import struct


def _cache():
    # the names in /etc/ld.so.cache (its glibc format), for this machine
    try:
        with open("/etc/ld.so.cache", "rb") as f:
            d = f.read()
    except OSError:
        return []
    at = d.find(b"glibc-ld.so.cache1.1")
    if at < 0:
        return []
    n = struct.unpack_from("<I", d, at + 20)[0]
    want = {("x86_64", 8): 0x0300, ("aarch64", 8): 0x0a00}.get((os.uname().machine, struct.calcsize("P")), -1)
    out = []
    for i in range(n):
        flags, key, value, osv, hw = struct.unpack_from("<iIIIQ", d, at + 48 + 24 * i)
        if want >= 0 and flags & 0xff00 != want:
            continue
        s = at + key
        out.append(d[s:d.index(b"\0", s)].decode())
    return out


def find_library(name):
    p = "lib" + name + ".so"
    for f in _cache():
        if f.startswith(p) and (len(f) == len(p) or f[len(p)] == "."):
            if len(f) > len(p):
                return f
    return None


def dllist():
    out = []
    with open("/proc/self/maps") as f:
        for line in f:
            w = line.split(None, 5)
            if len(w) == 6 and ".so" in w[5] and w[5].strip() not in out:
                out.append(w[5].strip())
    return out
