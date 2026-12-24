# SPDX-License-Identifier: 0BSD
"""The user database, read from /etc/passwd."""


class struct_passwd:
    def __init__(self, v):
        self.pw_name, self.pw_passwd, self.pw_uid, self.pw_gid, self.pw_gecos, self.pw_dir, self.pw_shell = v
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
        names = ("pw_name", "pw_passwd", "pw_uid", "pw_gid", "pw_gecos", "pw_dir", "pw_shell")
        return "pwd.struct_passwd(" + ", ".join(
            [names[i] + "=" + repr(self._v[i]) for i in range(len(names))]) + ")"


def getpwall():
    out = []
    with open("/etc/passwd") as f:
        for line in f.read().split("\n"):
            a = line.split(":")
            if len(a) == 7 and line[0] != "#":
                out.append(struct_passwd([a[0], a[1], int(a[2]), int(a[3]), a[4], a[5], a[6]]))
    return out


def getpwnam(name):
    if not isinstance(name, str):
        raise TypeError("getpwnam() argument must be str, not " + type(name).__name__)
    for e in getpwall():
        if e[0] == name:
            return e
    raise KeyError("getpwnam(): name not found: " + repr(name))


def getpwuid(id):
    for e in getpwall():
        if e[2] == id:
            return e
    raise KeyError("getpwuid(): uid not found: " + str(id))
