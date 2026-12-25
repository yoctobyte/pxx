# SPDX-License-Identifier: 0BSD
"""gettext for Nil Python: message catalogs, read from .mo files.

`gettext.install(domain)` gives the module that calls it the name `_`: there is
no builtins module to put it in, so other modules bind it themselves.
"""
import locale
import os
import struct
from typing import Any

__all__ = ["NullTranslations", "GNUTranslations", "Catalog", "bindtextdomain", "find",
           "translation", "install", "textdomain", "dgettext", "dngettext", "gettext",
           "ngettext", "pgettext", "dpgettext", "npgettext", "dnpgettext"]

_default_localedir = "/usr/share/locale"


# --- the plural expression, C's grammar over the one variable n ---------------

_LEVELS = [["||"], ["&&"], ["==", "!="], ["<", ">", "<=", ">="], ["+", "-"], ["*", "/", "%"]]


def _plural_tokens(text):
    out = []
    i = 0
    n = len(text)
    while i < n:
        c = text[i]
        if c == " " or c == "\t":
            i += 1
        elif c.isdigit():
            j = i
            while j < n and text[j].isdigit():
                j += 1
            out.append(text[i:j])
            i = j
        elif text[i:i + 2] in ("||", "&&", "==", "!=", "<=", ">="):
            out.append(text[i:i + 2])
            i += 2
        elif c in "n?:<>+-*/%!()":
            out.append(c)
            i += 1
        else:
            j = i
            while j < n and (text[j].isalnum() or text[j] == "_"):
                j += 1
            if j == i:
                raise ValueError("invalid token in plural form: " + c)
            raise ValueError("invalid token in plural form: " + text[i:j])
    out.append("")
    return out


class _Plural:
    """The expression as a tree, evaluated for a count."""

    def __init__(self, text):
        self.toks = _plural_tokens(text)
        self.at = 0
        self.depth = 0
        self.tree: Any = self._choice()
        if self.toks[self.at] != "":
            raise self._error()

    def _error(self) -> Any:
        t = self.toks[self.at]
        if t == "":
            return ValueError("unexpected end of plural form")
        return ValueError("unexpected token in plural form: " + t)

    def _choice(self) -> Any:
        self.depth += 1
        if self.depth > 20:
            raise ValueError("plural form expression is too complex")
        cond: Any = self._binary(0)
        if self.toks[self.at] == "?":
            self.at += 1
            yes: Any = self._choice()
            if self.toks[self.at] != ":":
                raise self._error()
            self.at += 1
            no: Any = self._choice()
            cond = ("?", cond, yes, no)
        self.depth -= 1
        return cond

    def _binary(self, level) -> Any:
        if level == len(_LEVELS):
            return self._unary()
        left: Any = self._binary(level + 1)
        while self.toks[self.at] in _LEVELS[level]:
            op = self.toks[self.at]
            self.at += 1
            right: Any = self._binary(level + 1)
            left = (op, left, right)
        return left

    def _unary(self) -> Any:
        t = self.toks[self.at]
        if t == "!":
            self.at += 1
            return ("!", self._unary())
        if t == "(":
            self.at += 1
            inner: Any = self._choice()
            if self.toks[self.at] != ")":
                raise ValueError("unbalanced parenthesis in plural form")
            self.at += 1
            return inner
        if t == "n":
            self.at += 1
            return ("n",)
        if t != "" and t[0].isdigit():
            self.at += 1
            return ("#", int(t))
        raise self._error()

    def _value(self, t: Any, n: int) -> int:
        op = t[0]
        if op == "n":
            return n
        if op == "#":
            return t[1]
        if op == "?":
            return self._value(t[2], n) if self._value(t[1], n) else self._value(t[3], n)
        if op == "!":
            return 0 if self._value(t[1], n) else 1
        a = self._value(t[1], n)
        if op == "||":
            return 1 if a or self._value(t[2], n) else 0
        if op == "&&":
            return 1 if a and self._value(t[2], n) else 0
        b = self._value(t[2], n)
        if op == "==":
            return 1 if a == b else 0
        if op == "!=":
            return 1 if a != b else 0
        if op == "<":
            return 1 if a < b else 0
        if op == ">":
            return 1 if a > b else 0
        if op == "<=":
            return 1 if a <= b else 0
        if op == ">=":
            return 1 if a >= b else 0
        if op == "+":
            return a + b
        if op == "-":
            return a - b
        if op == "*":
            return a * b
        if op == "/":
            return a // b
        return a % b

    def __call__(self, n: Any):
        return self._value(self.tree, _count(n))


def _count(n: Any) -> int:
    if isinstance(n, int):
        return n
    if isinstance(n, float):
        r = round(n)
        return r if r == n else 1000003          # no whole number: never the singular
    raise TypeError("Plural value must be an integer, got " + type(n).__name__)


def c2py(plural):
    """The C expression of a Plural-Forms header as a function of n."""
    if len(plural) > 1000:
        raise ValueError("plural form expression is too long")
    return _Plural(plural)


def _germanic(n: Any):
    return 0 if n == 1 else 1


# --- catalogs ------------------------------------------------------------------

class NullTranslations:
    def __init__(self, fp: Any = None):
        self._info = {}
        self._charset: Any = None
        self._fallback: Any = None
        if fp is not None:
            self._parse(fp)

    def _parse(self, fp: Any):
        pass

    def add_fallback(self, fallback: Any):
        if self._fallback:
            self._fallback.add_fallback(fallback)
        else:
            self._fallback = fallback

    def gettext(self, message: Any) -> Any:
        if self._fallback:
            return self._fallback.gettext(message)
        return message

    def ngettext(self, msgid1: Any, msgid2: Any, n: Any) -> Any:
        if self._fallback:
            return self._fallback.ngettext(msgid1, msgid2, n)
        return msgid1 if _count(n) == 1 else msgid2

    def pgettext(self, context: Any, message: Any) -> Any:
        if self._fallback:
            return self._fallback.pgettext(context, message)
        return message

    def npgettext(self, context: Any, msgid1: Any, msgid2: Any, n: Any) -> Any:
        if self._fallback:
            return self._fallback.npgettext(context, msgid1, msgid2, n)
        return msgid1 if _count(n) == 1 else msgid2

    def info(self):
        return self._info

    def charset(self):
        return self._charset

    def install(self, names: Any = None):
        raise NotImplementedError("a compiled program has no builtins to install _ in: "
                                  "write _ = translation.gettext")


class GNUTranslations(NullTranslations):
    LE_MAGIC = 0x950412de
    BE_MAGIC = 0xde120495
    CONTEXT = "%s\x04%s"
    VERSIONS = (0, 1)

    def _parse(self, fp: Any):
        filename = getattr(fp, "name", "")
        self._catalog: Any = {}
        self.plural: Any = _germanic
        buf = fp.read()
        size = len(buf)
        magic = struct.unpack("<I", buf[:4])[0]
        if magic == 0x950412de:
            order = "<"
        elif magic == 0xde120495:
            order = ">"
        else:
            raise OSError(0, "Bad magic number", filename)
        version, count, ids, texts = struct.unpack(order + "4I", buf[4:20])
        major = version >> 16
        if major not in (0, 1):
            raise OSError(0, "Bad version number " + str(major), filename)
        for i in range(count):
            idlen, idat = struct.unpack(order + "II", buf[ids:ids + 8])
            textlen, textat = struct.unpack(order + "II", buf[texts:texts + 8])
            if idat + idlen >= size or textat + textlen >= size:
                raise OSError(0, "File is corrupt", filename)
            msg = buf[idat:idat + idlen]
            text = buf[textat:textat + textlen]
            if idlen == 0:
                self._headers(text)
            charset = self._charset or "ascii"
            if b"\x00" in msg:
                one = str(msg.split(b"\x00")[0], charset)
                forms = text.split(b"\x00")
                for k in range(len(forms)):
                    self._catalog[(one, k)] = str(forms[k], charset)
            else:
                self._catalog[str(msg, charset)] = str(text, charset)
            ids += 8
            texts += 8

    def _headers(self, text: Any):
        last = ""
        for raw in text.split(b"\n"):
            item = raw.decode().strip()
            if not item or (item.startswith("#-#-#-#-#") and item.endswith("#-#-#-#-#")):
                continue
            k = ""
            v = ""
            if ":" in item:
                k, v = item.split(":", 1)
                k = k.strip().lower()
                v = v.strip()
                self._info[k] = v
                last = k
            elif last:
                self._info[last] += "\n" + item
            if k == "content-type":
                self._charset = v.split("charset=")[1]
            elif k == "plural-forms":
                self.plural = c2py(v.split(";")[1].split("plural=")[1])

    def gettext(self, message: Any) -> Any:
        found: Any = self._catalog.get(message)
        if found is None:
            found = self._catalog.get((message, self.plural(1)))
        if found is not None:
            return found
        if self._fallback:
            return self._fallback.gettext(message)
        return message

    def ngettext(self, msgid1: Any, msgid2: Any, n: Any) -> Any:
        found: Any = self._catalog.get((msgid1, self.plural(n)))
        if found is not None:
            return found
        if self._fallback:
            return self._fallback.ngettext(msgid1, msgid2, n)
        return msgid1 if n == 1 else msgid2

    def pgettext(self, context: Any, message: Any) -> Any:
        key = str(context) + "\x04" + str(message)
        found: Any = self._catalog.get(key)
        if found is None:
            found = self._catalog.get((key, self.plural(1)))
        if found is not None:
            return found
        if self._fallback:
            return self._fallback.pgettext(context, message)
        return message

    def npgettext(self, context: Any, msgid1: Any, msgid2: Any, n: Any) -> Any:
        key = str(context) + "\x04" + str(msgid1)
        found: Any = self._catalog.get((key, self.plural(n)))
        if found is not None:
            return found
        if self._fallback:
            return self._fallback.npgettext(context, msgid1, msgid2, n)
        return msgid1 if n == 1 else msgid2


# --- finding the files -----------------------------------------------------------

def _expand_lang(loc):
    """nl_NL.UTF-8@euro, and what it falls back to, down to nl."""
    loc = locale.normalize(loc)
    modifier = ""
    codeset = ""
    territory = ""
    at = loc.find("@")
    if at >= 0:
        modifier = loc[at:]
        loc = loc[:at]
    at = loc.find(".")
    if at >= 0:
        codeset = loc[at:]
        loc = loc[:at]
    at = loc.find("_")
    if at >= 0:
        territory = loc[at:]
        loc = loc[:at]
    out = []
    for m in ([modifier, ""] if modifier else [""]):
        for t in ([territory, ""] if territory else [""]):
            for c in ([codeset, ""] if codeset else [""]):
                out.append(loc + t + c + m)
    return out


def find(domain, localedir: Any = None, languages: Any = None, all=False) -> Any:
    if localedir is None:
        localedir = _default_localedir
    if languages is None:
        languages = []
        for name in ("LANGUAGE", "LC_ALL", "LC_MESSAGES", "LANG"):
            val = os.environ.get(name)
            if val:
                languages = val.split(":")
                break
        if "C" not in languages:
            languages.append("C")
    langs = []
    for lang in languages:
        for one in _expand_lang(lang):
            if one not in langs:
                langs.append(one)
    result = []
    for lang in langs:
        if lang == "C":
            break
        name = os.path.join(localedir, lang, "LC_MESSAGES", domain + ".mo")
        if os.path.exists(name):
            if not all:
                return name
            result.append(name)
    return result if all else None


_catalogs: Any = {}


def _load(path, class_: Any) -> Any:
    with open(path, "rb") as f:
        return class_(f)


def translation(domain, localedir: Any = None, languages: Any = None, class_: Any = None,
                fallback=False) -> Any:
    files: Any = find(domain, localedir, languages, True)
    if not files:
        if fallback:
            return NullTranslations()
        raise FileNotFoundError(2, "No translation file found for domain", domain)
    if class_ is None:
        class_ = GNUTranslations
    key = class_.__name__
    for name in files:
        key += "\n" + os.path.abspath(name)
    result: Any = _catalogs.get(key)
    if result is None:
        # a chain of its own for each list of files: the fallbacks differ
        for name in files:
            t: Any = _load(name, class_)
            if result is None:
                result = t
            else:
                result.add_fallback(t)
        _catalogs[key] = result
    return result


Catalog = translation


def install(domain, localedir: Any = None, *, names: Any = None) -> Any:
    # `gettext.install("app")` is compiled as `_ = gettext.install("app")`
    return translation(domain, localedir, fallback=True).gettext


# --- one domain for the whole program ----------------------------------------------

_localedirs: Any = {}
_domain = ["messages"]


def textdomain(domain: Any = None):
    if domain is not None:
        _domain[0] = domain
    return _domain[0]


def bindtextdomain(domain, localedir: Any = None):
    if localedir is not None:
        _localedirs[domain] = localedir
    return _localedirs.get(domain, _default_localedir)


def _of(domain) -> Any:
    return translation(domain, _localedirs.get(domain), fallback=True)


def dgettext(domain, message: Any) -> Any:
    return _of(domain).gettext(message)


def dngettext(domain, msgid1: Any, msgid2: Any, n: Any) -> Any:
    return _of(domain).ngettext(msgid1, msgid2, n)


def dpgettext(domain, context: Any, message: Any) -> Any:
    return _of(domain).pgettext(context, message)


def dnpgettext(domain, context: Any, msgid1: Any, msgid2: Any, n: Any) -> Any:
    return _of(domain).npgettext(context, msgid1, msgid2, n)


def gettext(message: Any) -> Any:
    return dgettext(_domain[0], message)


def ngettext(msgid1: Any, msgid2: Any, n: Any) -> Any:
    return dngettext(_domain[0], msgid1, msgid2, n)


def pgettext(context: Any, message: Any) -> Any:
    return dpgettext(_domain[0], context, message)


def npgettext(context: Any, msgid1: Any, msgid2: Any, n: Any) -> Any:
    return dnpgettext(_domain[0], context, msgid1, msgid2, n)
