# SPDX-License-Identifier: 0BSD
"""html.parser for Nil Python: HTMLParser, by the tokenizing rules of the HTML
standard. It calls a handler for every tag, text, comment and declaration."""
from typing import Any
from html import unescape, _names

_SPACE = " \t\n\r\f"
_LETTERS = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ"
_DIGITS = "0123456789"
_HEX = "0123456789abcdefABCDEF"
# elements whose text holds no tags; in the second group references still count
_RAW = ("script", "style", "xmp", "iframe", "noembed", "noframes")
_RAW_REFS = ("textarea", "title")


def _attr_text(s: str) -> str:
    """An attribute value: a name without ";" before "=" or a letter is text."""
    if "&" not in s:
        return s
    parts = s.split("&")
    out = [parts[0]]
    table = _names()
    for p in parts[1:]:
        k = 0
        while k < len(p) and (p[k] in _LETTERS or p[k] in _DIGITS):
            k += 1
        if k and not (p[k:k + 1] == ";" and p[:k + 1] in table):
            if p[k:k + 1] == "=" or p[:k] not in table:
                out.append("&" + p)
                continue
        out.append(unescape("&" + p))
    return "".join(out)


class HTMLParser:
    CDATA_CONTENT_ELEMENTS = ("script", "style")
    RCDATA_CONTENT_ELEMENTS = ("textarea", "title")

    def __init__(self, *, convert_charrefs=True, scripting=False):
        self.convert_charrefs = convert_charrefs
        self.scripting = scripting
        self.rawdata: str = ""
        self.lasttag: str = "???"
        self.cdata_elem: Any = None
        self.lineno = 1
        self.offset = 0
        self._start_text: Any = None
        self.reset()

    def reset(self):
        """Forget everything, unprocessed text too."""
        self.rawdata = ""
        self.lasttag = "???"
        self.cdata_elem = None
        self.lineno = 1
        self.offset = 0
        self._start_text = None

    def feed(self, data: str):
        """Handle more text; an unfinished tag at the end waits for the rest."""
        self.rawdata = self.rawdata + data
        self._go(False)

    def close(self):
        """Handle what is still waiting, as if the document ends here."""
        self._go(True)

    def getpos(self):
        return self.lineno, self.offset

    def get_starttag_text(self) -> Any:
        return self._start_text

    def set_cdata_mode(self, elem: str, *, escapable=False):
        self.cdata_elem = elem.lower()

    def clear_cdata_mode(self):
        self.cdata_elem = None

    def handle_startendtag(self, tag, attrs):
        self.handle_starttag(tag, attrs)
        self.handle_endtag(tag)

    def handle_starttag(self, tag, attrs):
        pass

    def handle_endtag(self, tag):
        pass

    def handle_charref(self, name):
        pass

    def handle_entityref(self, name):
        pass

    def handle_data(self, data):
        pass

    def handle_comment(self, data):
        pass

    def handle_decl(self, decl):
        pass

    def handle_pi(self, data):
        pass

    def unknown_decl(self, data):
        pass

    def _moved(self, i: int, j: int) -> int:
        """Keep the position up to date; the answer is j."""
        if j > i:
            lines = self.rawdata.count("\n", i, j)
            if lines:
                self.lineno += lines
                self.offset = j - self.rawdata.rindex("\n", i, j) - 1
            else:
                self.offset += j - i
        return j

    def _raw_end(self, i: int) -> int:
        """Where the end tag of the current raw text element begins, or -1."""
        s = self.rawdata
        name: str = self.cdata_elem
        n = len(name)
        while True:
            i = s.find("</", i)
            if i < 0:
                return -1
            e = i + 2 + n
            if s[i + 2:e].lower() == name and s[e:e + 1] and s[e] in " \t\n\r\f/>":
                return i
            i += 2

    def _text(self, i: int, j: int, refs: bool):
        """Text from i to j, which holds no tags."""
        s = self.rawdata
        if i >= j:
            return
        if self.convert_charrefs:
            self.handle_data(unescape(s[i:j]) if refs else s[i:j])
            self._moved(i, j)
            return
        if not refs:
            self.handle_data(s[i:j])
            self._moved(i, j)

    def _go(self, end: bool):
        s = self.rawdata
        n = len(s)
        i = 0
        while i < n:
            raw: Any = self.cdata_elem
            refs = raw is None or raw in _RAW_REFS
            if raw is None:
                stop = s.find("<", i)
            elif raw == "plaintext":
                stop = -1
            else:
                stop = self._raw_end(i)
            found = stop >= 0
            if not found:
                if raw is not None and raw != "plaintext" and not end:
                    if refs and not self.convert_charrefs:
                        i = self._with_refs(i, n, False, True)
                    break
                stop = n
            if self.convert_charrefs or not refs:
                if not found and not end and refs:
                    # a reference at the very end may go on in the next part
                    amp = s.rfind("&", max(i, n - 34))
                    if amp >= 0 and not [c for c in s[amp:] if c in " \t\n\r\f;"]:
                        break
                self._text(i, stop, refs)
                i = stop
            else:
                k = self._with_refs(i, stop, end, False)
                i = k
                if k < stop:
                    break
            if i >= n:
                break
            k = self._markup(i, end)
            if k < 0:
                break
            i = self._moved(i, k)
        self.rawdata = s[i:]

    def _with_refs(self, i: int, stop: int, end: bool, hold: bool) -> int:
        """Text whose references have their own handlers; answers where it stopped."""
        s = self.rawdata
        n = len(s)
        while i < stop:
            j = s.find("&", i, stop)
            if j < 0:
                if hold:
                    return i
                j = stop
            if j > i:
                self.handle_data(s[i:j])
                i = self._moved(i, j)
                continue
            k = i + 1
            number = s[k:k + 1] == "#"
            if number:
                k += 1
                digits = _DIGITS
                if s[k:k + 1] in ("x", "X"):
                    digits = _HEX
                    k += 1
                b = k
                while k < stop and s[k] in digits:
                    k += 1
                ok = k > b
                name = s[i + 2:k]
            else:
                b = k
                while k < stop and (s[k] in _LETTERS or k > b and (s[k] in _DIGITS or s[k] in "-.")):
                    k += 1
                ok = k > b
                name = s[b:k]
            if k >= n and not end:
                return i
            if ok:
                if number:
                    self.handle_charref(name)
                else:
                    self.handle_entityref(name)
                if s[k:k + 1] == ";":
                    k += 1
            else:
                if k < n:
                    k = i + 2 if number else i + 1
                self.handle_data(s[i:k])
            i = self._moved(i, k)
        return i

    def _markup(self, i: int, end: bool) -> int:
        """Handle the markup that begins at i. -1: it is not complete."""
        s = self.rawdata
        n = len(s)
        c = s[i + 1:i + 2]
        if c and c in _LETTERS:
            return self._start_tag(i, end)
        if c == "/":
            return self._end_tag(i, end)
        if c == "!":
            return self._declaration(i, end)
        if c == "?":
            j = s.find(">", i + 2)
            if j < 0:
                if not end:
                    return -1
                self.handle_pi(s[i + 2:])
                return n
            self.handle_pi(s[i + 2:j])
            return j + 1
        if not c and not end:
            return -1
        self.handle_data("<")
        return i + 1

    def _declaration(self, i: int, end: bool) -> int:
        s = self.rawdata
        n = len(s)
        if s.startswith("<!--", i):
            j = s.find("--", i + 4)
            while j >= 0:
                if s[j + 2:j + 3] == ">":
                    self.handle_comment(s[i + 4:j])
                    return j + 3
                if s[j + 2:j + 4] == "!>":
                    self.handle_comment(s[i + 4:j])
                    return j + 4
                j = s.find("--", j + 1)
            for short in ("<!-->", "<!--->"):
                if s.startswith(short, i):
                    self.handle_comment("")
                    return i + len(short)
            if not end:
                return -1
            rest = s[i + 4:]
            for tail in ("--!", "--", "-"):
                if rest.endswith(tail):
                    rest = rest[:-len(tail)]
                    break
            self.handle_comment(rest)
            return n
        if s.startswith("<![CDATA[", i):
            j = s.find("]]>", i + 9)
            if j >= 0:
                self.unknown_decl(s[i + 3:j])
                return j + 3
            if not end:
                return -1
            self.unknown_decl(s[i + 3:])
            return n
        j = s.find(">", i + 2)
        if j < 0 and not end:
            return -1
        k = n if j < 0 else j
        if s[i + 2:i + 9].lower() == "doctype":
            self.handle_decl(s[i + 2:k])
        else:
            self.handle_comment(s[i + 2:k])
        return n if j < 0 else j + 1

    def _attributes(self, k: int, attrs: list) -> int:
        """Read attributes from k; answers the place of ">", or -1."""
        s = self.rawdata
        n = len(s)
        while True:
            while k < n and (s[k] in _SPACE or s[k] == "/"):
                k += 1
            if k >= n:
                return -1
            if s[k] == ">":
                return k
            b = k
            k += 1
            while k < n and s[k] not in " \t\n\r\f/>=":
                k += 1
            name = s[b:k].lower()
            e = k
            while e < n and s[e] in _SPACE:
                e += 1
            if s[e:e + 1] != "=":
                attrs.append((name, None))
                continue
            k = e + 1
            while k < n and s[k] in _SPACE:
                k += 1
            if k >= n:
                return -1
            q = s[k]
            if q == '"' or q == "'":
                e = s.find(q, k + 1)
                if e < 0:
                    return -1
                attrs.append((name, _attr_text(s[k + 1:e])))
                k = e + 1
            else:
                b = k
                while k < n and s[k] not in " \t\n\r\f>":
                    k += 1
                attrs.append((name, _attr_text(s[b:k])))

    def _tag_name(self, k: int) -> int:
        s = self.rawdata
        n = len(s)
        while k < n and s[k] not in " \t\n\r\f/>":
            k += 1
        return k

    def _start_tag(self, i: int, end: bool) -> int:
        s = self.rawdata
        k = self._tag_name(i + 1)
        tag = s[i + 1:k].lower()
        attrs = []
        j = self._attributes(k, attrs)
        if j < 0:
            # a tag that never ends is dropped
            return len(s) if end else -1
        self._start_text = s[i:j + 1]
        self.lasttag = tag
        closed = s[j - 1] == "/"
        if closed and attrs and attrs[-1][1]:
            # "<a href=x/>": the slash belongs to the value
            last: str = attrs[-1][1]
            b = j - 1
            while b > i and s[b] not in " \t\n\r\f=\"'":
                b -= 1
            closed = not (s[b] == "=" and last.endswith("/"))
        if closed:
            self.handle_startendtag(tag, attrs)
        else:
            self.handle_starttag(tag, attrs)
            if tag in _RAW or tag in _RAW_REFS or tag == "plaintext" or self.scripting and tag == "noscript":
                self.set_cdata_mode(tag, escapable=tag in _RAW_REFS)
        return j + 1

    def _end_tag(self, i: int, end: bool) -> int:
        s = self.rawdata
        n = len(s)
        c = s[i + 2:i + 3]
        if not c:
            if not end:
                return -1
            self.handle_data("</")
            return n
        if c == ">":
            return i + 3
        if c not in _LETTERS:
            j = s.find(">", i + 2)
            if j < 0:
                if not end:
                    return -1
                self.handle_comment(s[i + 2:])
                return n
            self.handle_comment(s[i + 2:j])
            return j + 1
        k = self._tag_name(i + 2)
        tag = s[i + 2:k].lower()
        j = self._attributes(k, [])
        if j < 0:
            return n if end else -1
        self.handle_endtag(tag)
        self.clear_cdata_mode()
        return j + 1
