# SPDX-License-Identifier: 0BSD
"""filecmp: comparing files and directories. Written from the documented
behaviour."""
import io
import os
import stat

BUFSIZE = 8192
DEFAULT_IGNORES = ["RCS", "CVS", "tags", ".git", ".hg", ".bzr", "_darcs", "__pycache__"]
_known = {}


def clear_cache():
    _known.clear()


def _signature(st):
    return (stat.S_IFMT(st.st_mode), st.st_size, st.st_mtime)


def cmp(f1, f2, shallow=True) -> bool:
    """Do two files hold the same? With shallow, equal type, size and time do."""
    s1 = _signature(os.stat(f1))
    s2 = _signature(os.stat(f2))
    if s1[0] != stat.S_IFREG or s2[0] != stat.S_IFREG:
        return False
    if shallow and s1 == s2:
        return True
    if s1[1] != s2[1]:
        return False
    key = (f1, f2, s1, s2)
    if key in _known:
        return _known[key]
    same = _same(f1, f2)
    if len(_known) > 100:
        clear_cache()
    _known[key] = same
    return same


def _same(f1, f2) -> bool:
    with io.open(f1, "rb") as a:
        with io.open(f2, "rb") as b:
            while True:
                x = a.read(BUFSIZE)
                y = b.read(BUFSIZE)
                if x != y:
                    return False
                if not x:
                    return True


def cmpfiles(a, b, common, shallow=True):
    """The names in `common` that are the same, that differ, that cannot be read."""
    same = []
    different = []
    unread = []
    for name in common:
        try:
            if cmp(os.path.join(a, name), os.path.join(b, name), shallow):
                same.append(name)
            else:
                different.append(name)
        except (OSError, ValueError):
            unread.append(name)
    return same, different, unread


class dircmp:
    """Two directories side by side; each answer is worked out when asked."""

    def __init__(self, a, b, ignore=None, hide=None, *, shallow=True):
        self.left = a
        self.right = b
        self.hide = [os.curdir, os.pardir] if hide is None else hide
        self.ignore = DEFAULT_IGNORES if ignore is None else ignore
        self.shallow = shallow
        self._lists = None
        self._kinds = None
        self._files = None
        self._subs = None

    def _names(self):
        if self._lists is None:
            skip = list(self.hide) + list(self.ignore)
            left = sorted([n for n in os.listdir(self.left) if n not in skip])
            right = sorted([n for n in os.listdir(self.right) if n not in skip])
            self._lists = (left, right, [n for n in left if n in right],
                           [n for n in left if n not in right], [n for n in right if n not in left])
        return self._lists

    @property
    def left_list(self):
        return self._names()[0]

    @property
    def right_list(self):
        return self._names()[1]

    @property
    def common(self):
        return self._names()[2]

    @property
    def left_only(self):
        return self._names()[3]

    @property
    def right_only(self):
        return self._names()[4]

    def _split(self):
        if self._kinds is None:
            dirs = []
            files = []
            funny = []
            for n in self.common:
                try:
                    k1 = stat.S_IFMT(os.stat(os.path.join(self.left, n)).st_mode)
                    k2 = stat.S_IFMT(os.stat(os.path.join(self.right, n)).st_mode)
                except OSError:
                    funny.append(n)
                    continue
                if k1 != k2:
                    funny.append(n)
                elif k1 == stat.S_IFDIR:
                    dirs.append(n)
                elif k1 == stat.S_IFREG:
                    files.append(n)
                else:
                    funny.append(n)
            self._kinds = (dirs, files, funny)
        return self._kinds

    @property
    def common_dirs(self):
        return self._split()[0]

    @property
    def common_files(self):
        return self._split()[1]

    @property
    def common_funny(self):
        return self._split()[2]

    def _compared(self):
        if self._files is None:
            self._files = cmpfiles(self.left, self.right, self.common_files, self.shallow)
        return self._files

    @property
    def same_files(self):
        return self._compared()[0]

    @property
    def diff_files(self):
        return self._compared()[1]

    @property
    def funny_files(self):
        return self._compared()[2]

    @property
    def subdirs(self):
        if self._subs is None:
            self._subs = {}
            for n in self.common_dirs:
                self._subs[n] = dircmp(os.path.join(self.left, n), os.path.join(self.right, n),
                                       self.ignore, self.hide, shallow=self.shallow)
        return self._subs

    def report(self):
        print("diff", self.left, self.right)
        if self.left_only:
            print("Only in", self.left, ":", self.left_only)
        if self.right_only:
            print("Only in", self.right, ":", self.right_only)
        if self.same_files:
            print("Identical files :", self.same_files)
        if self.diff_files:
            print("Differing files :", self.diff_files)
        if self.funny_files:
            print("Trouble with common files :", self.funny_files)
        if self.common_dirs:
            print("Common subdirectories :", self.common_dirs)
        if self.common_funny:
            print("Common funny cases :", self.common_funny)

    def report_partial_closure(self):
        self.report()
        for d in self.subdirs.values():
            print()
            d.report()

    def report_full_closure(self):
        self.report()
        for d in self.subdirs.values():
            print()
            d.report_full_closure()
