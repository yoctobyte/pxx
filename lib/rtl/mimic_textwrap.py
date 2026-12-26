# SPDX-License-Identifier: 0BSD
"""textwrap: wrap and fill paragraphs, dedent, indent, shorten."""
from typing import Any

__all__ = ["TextWrapper", "wrap", "fill", "dedent", "indent", "shorten"]

_SPACES = "\t\n\x0b\x0c\r "


def _wordlike(c: str) -> bool:
    return c.isalnum() or c == "_"


def _letter(c: str) -> bool:
    return (c.isalnum() or c == "_") and not c.isdecimal()


def _before_dash(c: str) -> bool:
    return c in "!\"'&.,?" or _wordlike(c)


def _dash_end(text: str, at: int) -> int:
    """the end of a dash (`--` or more) between words that begins at `at`, or 0"""
    n = len(text)
    end = at
    while end < n and text[end] == "-":
        end += 1
    if end - at >= 2 and at > 0 and end < n and _before_dash(text[at - 1]) and _wordlike(text[end]):
        return end
    return 0


def _breaks_after(text: str, at: int) -> bool:
    """may a line end after the hyphen at `at`: goof-ball, e-mail-list, not -b or a-1"""
    n = len(text)
    if at < 2 or not _letter(text[at - 1]):
        return False
    if not _letter(text[at - 2]) and not (text[at - 2] == "-" and at > 2 and _letter(text[at - 3])):
        return False
    k = at + 1
    if k >= n or not _letter(text[k]):
        return False
    k += 1
    if k < n and text[k] == "-":
        k += 1
    return k < n and _letter(text[k])


class TextWrapper:
    def __init__(self, width: Any = 70, initial_indent: Any = "", subsequent_indent: Any = "",
                 expand_tabs: Any = True, replace_whitespace: Any = True,
                 fix_sentence_endings: Any = False, break_long_words: Any = True,
                 drop_whitespace: Any = True, break_on_hyphens: Any = True, tabsize: Any = 8, *,
                 max_lines: Any = None, placeholder: Any = " [...]"):
        self.width: Any = width
        self.initial_indent: Any = initial_indent
        self.subsequent_indent: Any = subsequent_indent
        self.expand_tabs: Any = expand_tabs
        self.replace_whitespace: Any = replace_whitespace
        self.fix_sentence_endings: Any = fix_sentence_endings
        self.break_long_words: Any = break_long_words
        self.drop_whitespace: Any = drop_whitespace
        self.break_on_hyphens: Any = break_on_hyphens
        self.tabsize: Any = tabsize
        self.max_lines: Any = max_lines
        self.placeholder: Any = placeholder

    def _munge_whitespace(self, text: Any) -> str:
        if not isinstance(text, str):
            raise AttributeError(f"'{type(text).__name__}' object has no attribute 'expandtabs'")
        t: str = text
        if self.expand_tabs:
            t = t.expandtabs(self.tabsize)
        if self.replace_whitespace:
            for c in "\t\n\x0b\x0c\r":
                t = t.replace(c, " ")
        return t

    def _split(self, text: str) -> list:
        """the text as runs of spaces, words and parts of words"""
        chunks = []
        n = len(text)
        i = 0
        while i < n:
            j = i
            while j < n and text[j] in _SPACES:
                j += 1
            if j == i:
                if self.break_on_hyphens:
                    j = _dash_end(text, i)
                    if j == 0:
                        j = i + 1
                        while j < n and text[j] not in _SPACES:
                            if text[j] == "-":
                                if _breaks_after(text, j):
                                    j += 1
                                    break
                                if _dash_end(text, j):
                                    break
                            j += 1
                else:
                    while j < n and text[j] not in _SPACES:
                        j += 1
            chunks.append(text[i:j])
            i = j
        return chunks

    def _fix_sentence_endings(self, chunks: list):
        i = 0
        while i < len(chunks) - 1:
            word: str = chunks[i]
            if chunks[i + 1] == " " and _ends_sentence(word):
                chunks[i + 1] = "  "
                i += 2
            else:
                i += 1

    def _split_chunks(self, text: Any) -> list:
        return self._split(self._munge_whitespace(text))

    def _wrap_chunks(self, chunks: list) -> list:
        width: Any = self.width
        limit: Any = self.max_lines
        placeholder: str = self.placeholder
        if width <= 0:
            raise ValueError("invalid width %r (must be > 0)" % (width,))
        if limit is not None:
            first: str = self.subsequent_indent if limit > 1 else self.initial_indent
            if len(first) + len(placeholder.lstrip()) > width:
                raise ValueError("placeholder too large for max width")
        lines = []
        at = 0
        n = len(chunks)
        while at < n:
            indent: str = self.subsequent_indent if lines else self.initial_indent
            room = width - len(indent)
            if self.drop_whitespace and lines and chunks[at].strip() == "":
                at += 1
            line = []
            used = 0
            while at < n and used + len(chunks[at]) <= room:
                line.append(chunks[at])
                used += len(chunks[at])
                at += 1
            if at < n and len(chunks[at]) > room:
                word: str = chunks[at]
                if self.break_long_words:
                    end = room - used
                    if room < 1:
                        end = 1
                    if self.break_on_hyphens and len(word) > end:
                        h = word.rfind("-", 0, end)
                        if h > 0 and word[:h].strip("-") != "":
                            end = h + 1
                    if end != 0:
                        line.append(word[:end])
                        chunks[at] = word[end:]
                elif not line:
                    line.append(word)
                    at += 1
                used = 0
                for part in line:
                    used += len(part)
            if self.drop_whitespace and line and line[-1].strip() == "":
                used -= len(line[-1])
                line.pop()
            if not line:
                continue
            rest = n - at
            if (limit is None or len(lines) + 1 < limit or
                    ((rest == 0 or (self.drop_whitespace and rest == 1 and chunks[at].strip() == ""))
                     and used <= room)):
                lines.append(indent + "".join(line))
                continue
            # the last line there may be, and text is left: end it with the placeholder
            done = False
            while line:
                if line[-1].strip() != "" and used + len(placeholder) <= room:
                    lines.append(indent + "".join(line) + placeholder)
                    done = True
                    break
                used -= len(line[-1])
                line.pop()
            if not done:
                if lines:
                    before: str = lines[-1].rstrip()
                    if len(before) + len(placeholder) <= width:
                        lines[-1] = before + placeholder
                        break
                lines.append(indent + placeholder.lstrip())
            break
        return lines

    def wrap(self, text: Any) -> list:
        chunks = self._split_chunks(text)
        if self.fix_sentence_endings:
            self._fix_sentence_endings(chunks)
        return self._wrap_chunks(chunks)

    def fill(self, text: Any) -> str:
        return "\n".join(self.wrap(text))


def _ends_sentence(word: str) -> bool:
    k = len(word)
    if k and word[k - 1] in "\"'":
        k -= 1
    return k >= 2 and word[k - 1] in ".!?" and "a" <= word[k - 2] <= "z"


def wrap(text: Any, width: Any = 70, **kwargs) -> list:
    return TextWrapper(width=width, **kwargs).wrap(text)


def fill(text: Any, width: Any = 70, **kwargs) -> str:
    return TextWrapper(width=width, **kwargs).fill(text)


def shorten(text: Any, width: Any, **kwargs) -> str:
    w = TextWrapper(width=width, max_lines=1, **kwargs)
    return w.fill(" ".join(text.strip().split()))


def dedent(text: Any) -> str:
    if not isinstance(text, str):
        raise TypeError("expected str object, not %r" % type(text).__name__)
    lines = text.split("\n")
    margin: Any = None
    for i in range(len(lines)):
        line: str = lines[i]
        if line == "" or line.isspace():
            lines[i] = ""
            continue
        lead = line[:len(line) - len(line.lstrip(" \t"))]
        if margin is None:
            margin = lead
        elif not lead.startswith(margin):
            k = 0
            while k < len(lead) and k < len(margin) and lead[k] == margin[k]:
                k += 1
            margin = lead[:k]
    if margin:
        cut = len(margin)
        lines = [s[cut:] for s in lines]
    return "\n".join(lines)


def indent(text: Any, prefix: Any, predicate: Any = None) -> str:
    out = []
    for line in text.splitlines(True):
        if (predicate(line) if predicate is not None else line.strip() != ""):
            out.append(prefix)
        out.append(line)
    return "".join(out)
