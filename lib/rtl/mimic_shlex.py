# SPDX-License-Identifier: 0BSD
"""mimic_shlex -- CPython's `shlex`: split, join and quote.

Reached as `import shlex`, which the NilPy import resolver maps to this file.
test/test_nilpy_shlex.npy compares it with CPython. NOT HERE: the `shlex`
tokenizer class itself.
"""

_SAFE = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789@%+=:,./-_"


def quote(s):
    """s as one word of a shell command."""
    if not s:
        return "''"
    for c in s:
        if c not in _SAFE:
            return "'" + s.replace("'", "'\"'\"'") + "'"
    return s


def join(split_command):
    return " ".join([quote(a) for a in split_command])


def split(s, comments=False, posix=True):
    """The words of s, by the shell's quoting rules."""
    if s is None:
        raise ValueError("s argument must not be None")
    out = []
    word = []
    have = False                 # a word has begun, perhaps an empty one
    i = 0
    n = len(s)
    while i < n:
        c = s[i]
        i += 1
        if c in " \t\r\n":
            if have:
                out.append("".join(word))
                word = []
                have = False
        elif c == "#" and comments and not have:
            while i < n and s[i] != "\n":
                i += 1
        elif c == "\\" and posix:
            if i >= n:
                raise ValueError("No escaped character")
            word.append(s[i])
            i += 1
            have = True
        elif c == "'" or c == '"':
            have = True
            if not posix:
                word.append(c)
            while True:
                if i >= n:
                    raise ValueError("No closing quotation")
                x = s[i]
                i += 1
                if x == c:
                    break
                if x == "\\" and c == '"' and posix:
                    if i >= n:
                        raise ValueError("No escaped character")
                    # within double quotes it only escapes itself and the quote
                    if s[i] != '"' and s[i] != "\\":
                        word.append("\\")
                    word.append(s[i])
                    i += 1
                else:
                    word.append(x)
            if not posix:
                word.append(c)
        else:
            word.append(c)
            have = True
    if have:
        out.append("".join(word))
    return out
