# SPDX-License-Identifier: 0BSD
"""fnmatch for Nil Python: shell patterns (`*`, `?`, `[seq]`, `[!seq]`) on names.

On POSIX the case of a name counts, so fnmatch() is fnmatchcase(). str only.
"""

__all__ = ["filter", "filterfalse", "fnmatch", "fnmatchcase", "translate"]


def _class_end(pat, i):
    """Index just past the `]` closing the class that opens at pat[i], or -1
    when it never closes (then `[` is an ordinary character)."""
    j = i + 1
    if j < len(pat) and pat[j] == "!":
        j += 1
    if j < len(pat) and pat[j] == "]":
        j += 1
    while j < len(pat) and pat[j] != "]":
        j += 1
    if j >= len(pat):
        return -1
    return j + 1


def _class_has(pat, lo, hi, ch):
    """Does the class body pat[lo:hi] (no brackets, no `!`) contain ch?"""
    k = lo
    while k < hi:
        if k + 2 < hi and pat[k + 1] == "-":
            if pat[k] <= ch and ch <= pat[k + 2]:
                return True
            k += 3
        else:
            if pat[k] == ch:
                return True
            k += 1
    return False


def fnmatchcase(name, pat):
    """Does name match the pattern? Iterative, with one backtrack point for
    the most recent `*`, so a pattern costs O(len(name) * len(pat)) at worst."""
    n = 0
    p = 0
    star_p = -1
    star_n = 0
    while n < len(name):
        ok = False
        if p < len(pat):
            c = pat[p]
            if c == "*":
                star_p = p
                star_n = n
                p += 1
                continue
            if c == "?":
                ok = True
                p += 1
            elif c == "[" and _class_end(pat, p) > 0:
                end = _class_end(pat, p)
                lo = p + 1
                neg = False
                if pat[lo] == "!":
                    neg = True
                    lo += 1
                hit = _class_has(pat, lo, end - 1, name[n])
                if hit != neg:
                    ok = True
                    p = end
            elif c == name[n]:
                ok = True
                p += 1
        if ok:
            n += 1
        elif star_p >= 0:
            star_n += 1
            n = star_n
            p = star_p + 1
        else:
            return False
    while p < len(pat) and pat[p] == "*":
        p += 1
    return p == len(pat)


def fnmatch(name, pat):
    return fnmatchcase(name, pat)


def filter(names, pat):
    return [n for n in names if fnmatchcase(n, pat)]


def filterfalse(names, pat):
    return [n for n in names if not fnmatchcase(n, pat)]


def translate(pat):
    """The pattern as a regular expression for re.match()."""
    out = ""
    i = 0
    while i < len(pat):
        c = pat[i]
        i += 1
        if c == "*":
            while i < len(pat) and pat[i] == "*":
                i += 1
            out += ".*"
        elif c == "?":
            out += "."
        elif c == "[" and _class_end(pat, i - 1) > 0:
            end = _class_end(pat, i - 1)
            body = pat[i:end - 1].replace("\\", "\\\\")
            if body[0] == "!":
                body = "^" + body[1:]
            elif body[0] in "^[":
                body = "\\" + body
            out += "[" + body + "]"
            i = end
        elif c.isalnum() or c == "_" or ord(c) > 127 or c in "!\"%',/:;<=>@`":
            out += c
        else:
            out += "\\" + c
    return "(?s:" + out + ")\\Z"
