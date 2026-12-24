# SPDX-License-Identifier: 0BSD
"""getopt: options in the manner of C's getopt()."""
import os
from typing import Any

__all__ = ["GetoptError", "error", "getopt", "gnu_getopt"]


class GetoptError(Exception):
    def __init__(self, msg: Any, opt: Any = ""):
        self.msg: Any = msg
        self.opt: Any = opt
        Exception.__init__(self, msg, opt)

    def __str__(self):
        return self.msg


error = GetoptError


def _long_names(longopts: Any) -> list:
    if isinstance(longopts, str):
        return [longopts]
    return list(longopts)


def getopt(args: Any, shortopts: Any, longopts: Any = []) -> tuple:
    """options up to the first argument that is none"""
    names = _long_names(longopts)
    opts: Any = []
    rest: Any = list(args)
    while rest and rest[0].startswith("-") and rest[0] != "-":
        if rest[0] == "--":
            rest = rest[1:]
            break
        rest = _one(opts, rest, shortopts, names)
    return opts, rest


def gnu_getopt(args: Any, shortopts: Any, longopts: Any = []) -> tuple:
    """options and arguments in any order"""
    names = _long_names(longopts)
    opts: Any = []
    plain: Any = []
    rest: Any = list(args)
    in_order = False
    first_ends = False
    if shortopts.startswith("-"):
        shortopts = shortopts[1:]
        in_order = True
    elif shortopts.startswith("+"):
        shortopts = shortopts[1:]
        first_ends = True
    elif os.environ.get("POSIXLY_CORRECT"):
        first_ends = True
    while rest:
        word: str = rest[0]
        if word == "--":
            plain += rest[1:]
            break
        if word.startswith("-") and word != "-":
            if in_order and plain:
                opts.append((None, plain))
                plain = []
            rest = _one(opts, rest, shortopts, names)
        elif first_ends:
            plain += rest
            break
        else:
            plain.append(word)
            rest = rest[1:]
    return opts, plain


def _one(opts: Any, rest: Any, shortopts: Any, names: Any) -> Any:
    word: str = rest[0]
    if word.startswith("--"):
        return _long(opts, word[2:], names, rest[1:])
    return _short(opts, word[1:], shortopts, rest[1:])


def _long(opts: Any, word: str, names: Any, rest: Any) -> Any:
    value: Any = None
    at = word.find("=")
    if at >= 0:
        value = word[at + 1:]
        word = word[:at]
    takes, name = _long_match(word, names)
    if takes == 0:
        if value is not None:
            raise GetoptError("option --%s must not have an argument" % name, name)
    elif value is None and takes == 1:
        if not rest:
            raise GetoptError("option --%s requires argument" % name, name)
        value = rest[0]
        rest = rest[1:]
    opts.append(("--" + name, value or ""))
    return rest


def _long_match(word: str, names: Any) -> tuple:
    """does the option take an argument (0 no, 1 yes, 2 it may), and its full name"""
    found = [n for n in names if n.startswith(word)]
    if not found:
        raise GetoptError("option --%s not recognized" % word, word)
    if word in found:
        return 0, word
    if word + "=" in found:
        return 1, word
    if word + "=?" in found:
        return 2, word
    if len(found) > 1:
        raise GetoptError("option --%s not a unique prefix; possible options: %s"
                          % (word, ", ".join(found)), word)
    name: str = found[0]
    if name.endswith("=?"):
        return 2, name[:-2]
    if name.endswith("="):
        return 1, name[:-1]
    return 0, name


def _short(opts: Any, letters: str, shortopts: Any, rest: Any) -> Any:
    while letters:
        c = letters[0]
        letters = letters[1:]
        takes = _short_takes(c, shortopts)
        value: Any = ""
        if takes:
            if letters == "" and takes == 1:
                if not rest:
                    raise GetoptError("option -%s requires argument" % c, c)
                letters = rest[0]
                rest = rest[1:]
            value = letters
            letters = ""
        opts.append(("-" + c, value))
    return rest


def _short_takes(c: str, shortopts: Any) -> int:
    for i in range(len(shortopts)):
        if shortopts[i] == c and c != ":":
            if shortopts.startswith("::", i + 1):
                return 2
            return 1 if shortopts.startswith(":", i + 1) else 0
    raise GetoptError("option -%s not recognized" % c, c)
