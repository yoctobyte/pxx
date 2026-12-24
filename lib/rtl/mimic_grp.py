# SPDX-License-Identifier: 0BSD
"""The group database, read from /etc/group."""


class struct_group:
    def __init__(self, v):
        self.gr_name, self.gr_passwd, self.gr_gid, self.gr_mem = v
        self._v = tuple(v)

    def __getitem__(self, i):
        return self._v[i]

    def __len__(self):
        return len(self._v)

    def __iter__(self):
        return iter(self._v)

    def __eq__(self, other):
        return self._v == tuple(other)

    def __repr__(self):
        names = ("gr_name", "gr_passwd", "gr_gid", "gr_mem")
        return "grp.struct_group(" + ", ".join(
            [names[i] + "=" + repr(self._v[i]) for i in range(len(names))]) + ")"


def getgrall():
    out = []
    with open("/etc/group") as f:
        for line in f.read().split("\n"):
            a = line.split(":")
            if len(a) == 4 and line[0] != "#":
                out.append(struct_group([a[0], a[1], int(a[2]), a[3].split(",") if a[3] else []]))
    return out


def getgrnam(name):
    if not isinstance(name, str):
        raise TypeError("getgrnam() argument must be str, not " + type(name).__name__)
    for e in getgrall():
        if e[0] == name:
            return e
    raise KeyError("getgrnam(): name not found: " + repr(name))


def getgrgid(id):
    for e in getgrall():
        if e[2] == id:
            return e
    raise KeyError("getgrgid(): gid not found: " + str(id))
