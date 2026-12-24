# SPDX-License-Identifier: 0BSD
"""configparser: INI files. RawConfigParser, ConfigParser with %(name)s values,
ExtendedInterpolation with ${section:name}, sections as mappings, converters."""
import os
import sys
from typing import Any

__all__ = ("NoSectionError", "DuplicateOptionError", "DuplicateSectionError",
           "NoOptionError", "InterpolationError", "InterpolationDepthError",
           "InterpolationMissingOptionError", "InterpolationSyntaxError",
           "ParsingError", "MissingSectionHeaderError",
           "MultilineContinuationError", "UnnamedSectionDisabledError",
           "InvalidWriteError", "ConfigParser", "RawConfigParser",
           "Interpolation", "BasicInterpolation", "ExtendedInterpolation",
           "SectionProxy", "ConverterMapping",
           "DEFAULTSECT", "MAX_INTERPOLATION_DEPTH", "UNNAMED_SECTION")

DEFAULTSECT = "DEFAULT"
MAX_INTERPOLATION_DEPTH = 10


class _UnnamedSection:
    def __repr__(self):
        return "<UNNAMED_SECTION>"


UNNAMED_SECTION: Any = _UnnamedSection()
_UNSET: Any = object()


class Error(Exception):
    def __init__(self, msg=""):
        self.message = msg
        Exception.__init__(self, msg)

    def __repr__(self):
        return self.message

    def __str__(self):
        return self.message


class NoSectionError(Error):
    def __init__(self, section: Any):
        Error.__init__(self, "No section: %r" % (section,))
        self.section = section
        self.args = (section,)


class DuplicateSectionError(Error):
    def __init__(self, section: Any, source: Any = None, lineno: Any = None):
        if source is not None:
            text = "While reading from " + repr(source)
            if lineno is not None:
                text += " [line %2d]" % lineno
            text += ": section " + repr(section) + " already exists"
        else:
            text = "Section " + repr(section) + " already exists"
        Error.__init__(self, text)
        self.section = section
        self.source = source
        self.lineno = lineno
        self.args = (section, source, lineno)


class DuplicateOptionError(Error):
    def __init__(self, section: Any, option: Any, source: Any = None, lineno: Any = None):
        where = "option " + repr(option) + " in section " + repr(section) + " already exists"
        if source is not None:
            text = "While reading from " + repr(source)
            if lineno is not None:
                text += " [line %2d]" % lineno
            text += ": " + where
        else:
            text = "O" + where[1:]
        Error.__init__(self, text)
        self.section = section
        self.option = option
        self.source = source
        self.lineno = lineno
        self.args = (section, option, source, lineno)


class NoOptionError(Error):
    def __init__(self, option: Any, section: Any):
        Error.__init__(self, "No option %r in section: %r" % (option, section))
        self.option = option
        self.section = section
        self.args = (option, section)


class InterpolationError(Error):
    def __init__(self, option: Any, section: Any, msg: Any):
        Error.__init__(self, msg)
        self.option = option
        self.section = section
        self.args = (option, section, msg)


class InterpolationMissingOptionError(InterpolationError):
    def __init__(self, option: Any, section: Any, rawval: Any, reference: Any):
        InterpolationError.__init__(
            self, option, section,
            "Bad value substitution: option %r in section %r contains an interpolation key %r "
            "which is not a valid option name. Raw value: %r" % (option, section, reference, rawval))
        self.reference = reference
        self.args = (option, section, rawval, reference)


class InterpolationSyntaxError(InterpolationError):
    pass


class InterpolationDepthError(InterpolationError):
    def __init__(self, option: Any, section: Any, rawval: Any):
        InterpolationError.__init__(
            self, option, section,
            "Recursion limit exceeded in value substitution: option %r in section %r contains an "
            "interpolation key which cannot be substituted in %d steps. Raw value: %r"
            % (option, section, MAX_INTERPOLATION_DEPTH, rawval))
        self.args = (option, section, rawval)


class ParsingError(Error):
    def __init__(self, source: Any, *lines):
        Error.__init__(self, "Source contains parsing errors: %r" % (source,))
        self.source = source
        self.errors = []
        self.args = (source,)
        for lineno, line in lines:
            self.append(lineno, line)

    def append(self, lineno: Any, line: Any):
        self.errors.append((lineno, line))
        self.message += "\n\t[line %2d]: %s" % (lineno, repr(line))

    def combine(self, others: Any):
        for other in others:
            for lineno, line in other.errors:
                self.append(lineno, line)
        return self


class MissingSectionHeaderError(ParsingError):
    def __init__(self, filename: Any, lineno: Any, line: Any):
        Error.__init__(self, "File contains no section headers.\nfile: %r, line: %d\n%r"
                       % (filename, lineno, line))
        self.source = filename
        self.lineno = lineno
        self.line = line
        self.errors = []
        self.args = (filename, lineno, line)


class MultilineContinuationError(ParsingError):
    def __init__(self, filename: Any, lineno: Any, line: Any):
        Error.__init__(self, "Key without value continued with an indented line.\nfile: %r, line: %d\n%r"
                       % (filename, lineno, line))
        self.source = filename
        self.lineno = lineno
        self.line = line
        self.errors = []
        self.args = (filename, lineno, line)


class UnnamedSectionDisabledError(Error):
    def __init__(self):
        Error.__init__(self, "Support for UNNAMED_SECTION is disabled.")


class InvalidWriteError(Error):
    pass


class Interpolation:
    """Values as they are written."""

    def before_get(self, parser: Any, section: Any, option: Any, value: Any, defaults: Any) -> Any:
        return value

    def before_set(self, parser: Any, section: Any, option: Any, value: Any) -> Any:
        return value

    def before_read(self, parser: Any, section: Any, option: Any, value: Any) -> Any:
        return value

    def before_write(self, parser: Any, section: Any, option: Any, value: Any) -> Any:
        return value


class BasicInterpolation(Interpolation):
    """%(name)s is the option `name` of the section or of the defaults; %% is a %."""

    def before_get(self, parser: Any, section: Any, option: Any, value: Any, defaults: Any) -> Any:
        parts = []
        self._some(parser, option, parts, value, section, defaults, 1)
        return "".join(parts)

    def before_set(self, parser: Any, section: Any, option: Any, value: Any) -> Any:
        rest = _without_references(value.replace("%%", ""), "%(", ")s")
        if "%" in rest:
            raise ValueError("invalid interpolation syntax in %r at position %d"
                             % (value, rest.find("%")))
        return value

    def _some(self, parser: Any, option: Any, parts: Any, rest: Any, section: Any,
              names: Any, depth: int) -> None:
        raw = parser.get(section, option, raw=True, fallback=rest)
        if depth > MAX_INTERPOLATION_DEPTH:
            raise InterpolationDepthError(option, section, raw)
        while rest:
            at = rest.find("%")
            if at < 0:
                parts.append(rest)
                return
            if at > 0:
                parts.append(rest[:at])
                rest = rest[at:]
            c = rest[1:2]
            if c == "%":
                parts.append("%")
                rest = rest[2:]
            elif c == "(":
                end = rest.find(")s")
                if end <= 2 or ")" in rest[2:end]:
                    raise InterpolationSyntaxError(
                        option, section, "bad interpolation variable reference %r" % rest)
                name = parser.optionxform(rest[2:end])
                rest = rest[end + 2:]
                if name not in names:
                    raise InterpolationMissingOptionError(option, section, raw, name)
                value = names[name]
                if value is not None and "%" in value:
                    self._some(parser, option, parts, value, section, names, depth + 1)
                else:
                    parts.append(value)
            else:
                raise InterpolationSyntaxError(
                    option, section, "'%%' must be followed by '%%' or '(', found: %r" % (rest,))


class ExtendedInterpolation(Interpolation):
    """${name} and ${section:name}; $$ is a $."""

    def before_get(self, parser: Any, section: Any, option: Any, value: Any, defaults: Any) -> Any:
        parts = []
        self._some(parser, option, parts, value, section, defaults, 1)
        return "".join(parts)

    def before_set(self, parser: Any, section: Any, option: Any, value: Any) -> Any:
        rest = _without_references(value.replace("$$", ""), "${", "}")
        if "$" in rest:
            raise ValueError("invalid interpolation syntax in %r at position %d"
                             % (value, rest.find("$")))
        return value

    def _some(self, parser: Any, option: Any, parts: Any, rest: Any, section: Any,
              names: Any, depth: int) -> None:
        raw = parser.get(section, option, raw=True, fallback=rest)
        if depth > MAX_INTERPOLATION_DEPTH:
            raise InterpolationDepthError(option, section, raw)
        while rest:
            at = rest.find("$")
            if at < 0:
                parts.append(rest)
                return
            if at > 0:
                parts.append(rest[:at])
                rest = rest[at:]
            c = rest[1:2]
            if c == "$":
                parts.append("$")
                rest = rest[2:]
            elif c == "{":
                end = rest.find("}")
                if end <= 2:
                    raise InterpolationSyntaxError(
                        option, section, "bad interpolation variable reference %r" % rest)
                reference = rest[2:end]
                path = reference.split(":")
                rest = rest[end + 1:]
                where: Any = section
                name: Any = option
                value: Any = None
                try:
                    if len(path) == 1:
                        name = parser.optionxform(path[0])
                        value = names[name]
                    elif len(path) == 2:
                        where = path[0]
                        name = parser.optionxform(path[1])
                        value = parser.get(where, name, raw=True)
                    else:
                        raise InterpolationSyntaxError(
                            option, section, "More than one ':' found: %r" % (rest,))
                except (KeyError, NoSectionError, NoOptionError):
                    raise InterpolationMissingOptionError(option, section, raw, reference)
                if value is None:
                    continue
                if "$" in value:
                    others = names
                    if len(path) == 2:
                        others = dict(parser.items(where, raw=True))
                    self._some(parser, name, parts, value, where, others, depth + 1)
                else:
                    parts.append(value)
            else:
                raise InterpolationSyntaxError(
                    option, section, "'$' must be followed by '$' or '{', found: %r" % (rest,))


def _without_references(text: Any, start: str, end: str) -> str:
    """text without the well-formed references in it"""
    out = []
    at = 0
    while True:
        a = text.find(start, at)
        if a < 0:
            break
        close = text.find(end[0], a + 2)
        if close > a + 2 and text[close:close + len(end)] == end:
            out.append(text[at:a])
            at = close + len(end)
        else:
            out.append(text[at:a + 1])
            at = a + 1
    out.append(text[at:])
    return "".join(out)


class RawConfigParser:
    BOOLEAN_STATES = {"1": True, "yes": True, "true": True, "on": True,
                      "0": False, "no": False, "false": False, "off": False}

    def __init__(self, defaults: Any = None, dict_type: Any = dict, allow_no_value: Any = False, *,
                 delimiters: Any = ("=", ":"), comment_prefixes: Any = ("#", ";"),
                 inline_comment_prefixes: Any = None, strict: Any = True,
                 empty_lines_in_values: Any = True, default_section: Any = DEFAULTSECT,
                 interpolation: Any = _UNSET, converters: Any = _UNSET,
                 allow_unnamed_section: Any = False):
        if isinstance(comment_prefixes, str):
            comment_prefixes = tuple(comment_prefixes)
        if isinstance(inline_comment_prefixes, str):
            inline_comment_prefixes = tuple(inline_comment_prefixes)
        self._converters = ConverterMapping(self)
        self._sections: Any = {}
        self._defaults: Any = {}
        self._proxies: Any = {}
        self._delimiters: Any = tuple(delimiters)
        self._comment_prefixes: Any = tuple(comment_prefixes or ())
        self._inline_comment_prefixes: Any = tuple(inline_comment_prefixes or ())
        self._strict = bool(strict)
        self._allow_no_value = bool(allow_no_value)
        self._empty_lines_in_values = bool(empty_lines_in_values)
        self._allow_unnamed_section = bool(allow_unnamed_section)
        self.default_section: Any = default_section
        self._proxies[default_section] = SectionProxy(self, default_section)
        self._interpolation: Any = interpolation
        if interpolation is _UNSET:
            self._interpolation = self._default_interpolation()
        if self._interpolation is None:
            self._interpolation = Interpolation()
        if not isinstance(self._interpolation, Interpolation):
            raise TypeError("interpolation= must be None or an instance of Interpolation, not a "
                            "different type: %r" % (interpolation,))
        if converters is not _UNSET and converters is not None:
            for name, conv in converters.items():
                self._converters[name] = conv
        if defaults:
            self._read_defaults(defaults)

    def _default_interpolation(self) -> Any:
        return None

    def _read_defaults(self, defaults: Any):
        for key, value in defaults.items():
            self._defaults[self.optionxform(key)] = value

    def optionxform(self, optionstr: str) -> str:
        return optionstr.lower()

    @property
    def converters(self):
        return self._converters

    # the mapping of sections

    def defaults(self):
        return self._defaults

    def sections(self) -> list:
        return list(self._sections)

    def add_section(self, section: Any):
        if section == self.default_section:
            raise ValueError("Invalid section name: %r" % (section,))
        if section is UNNAMED_SECTION and not self._allow_unnamed_section:
            raise UnnamedSectionDisabledError()
        if section in self._sections:
            raise DuplicateSectionError(section)
        self._new_section(section)

    def _new_section(self, section: Any):
        self._sections[section] = {}
        self._proxies[section] = SectionProxy(self, section)
        for name, conv in self._converters.items():
            if name not in ("int", "float", "boolean"):
                _add_getter(self._proxies[section], name, conv)

    def has_section(self, section: Any) -> bool:
        return section in self._sections

    def options(self, section: Any) -> list:
        if section not in self._sections:
            raise NoSectionError(section)
        names = dict(self._sections[section])
        for name in self._defaults:
            names[name] = None
        return list(names)

    def __getitem__(self, key: Any) -> Any:
        if key != self.default_section and not self.has_section(key):
            raise KeyError(key)
        return self._proxies[key]

    def __setitem__(self, key: Any, value: Any):
        if key in self and self[key] is value:
            return
        if key == self.default_section:
            self._defaults.clear()
        elif key in self._sections:
            self._sections[key].clear()
        self.read_dict({key: value})

    def __delitem__(self, key: Any):
        if key == self.default_section:
            raise ValueError("Cannot remove the default section.")
        if not self.has_section(key):
            raise KeyError(key)
        self.remove_section(key)

    def __contains__(self, key: Any) -> bool:
        return key == self.default_section or self.has_section(key)

    def __len__(self) -> int:
        return len(self._sections) + 1

    def __iter__(self):
        return iter([self.default_section] + list(self._sections))

    def __eq__(self, other: Any) -> bool:
        return _same_mapping(self, other)

    def __hash__(self):
        return id(self)

    def keys(self) -> list:
        return [self.default_section] + list(self._sections)

    def values(self) -> list:
        return [self._proxies[name] for name in self.keys()]

    def pop(self, key: Any, default: Any = _UNSET) -> Any:
        if key not in self:
            if default is _UNSET:
                raise KeyError(key)
            return default
        proxy = self[key]
        del self[key]
        return proxy

    def popitem(self) -> tuple:
        for name in self.sections():
            proxy = self[name]
            del self[name]
            return name, proxy
        raise KeyError

    def clear(self):
        for name in self.sections():
            self.remove_section(name)

    def update(self, other: Any = (), **more):
        pairs: Any = other.items() if hasattr(other, "items") else other
        for key, value in pairs:
            self[key] = value
        for key, value in more.items():
            self[key] = value

    def setdefault(self, key: Any, default: Any = None) -> Any:
        if key not in self:
            self[key] = default
        return self[key]

    # reading

    def read(self, filenames: Any, encoding: Any = None) -> list:
        if isinstance(filenames, (str, bytes)) or hasattr(filenames, "__fspath__"):
            filenames = [filenames]
        done = []
        for name in filenames:
            path: Any = os.fspath(name)
            if isinstance(path, bytes):
                path = os.fsdecode(path)
            try:
                fp = open(path, encoding=encoding)
            except OSError:
                continue
            try:
                self._read(fp, path)
            finally:
                fp.close()
            done.append(os.fspath(name))
        return done

    def read_file(self, f: Any, source: Any = None):
        if source is None:
            source = getattr(f, "name", "<???>")
        self._read(f, source)

    def read_string(self, string: str, source: Any = "<string>"):
        self._read(_lines(string), source)

    def read_dict(self, dictionary: Any, source: Any = "<dict>"):
        seen: Any = set()
        for name, content in dictionary.items():
            section: Any = name if name is UNNAMED_SECTION else str(name)
            try:
                self.add_section(section)
            except (DuplicateSectionError, ValueError):
                if self._strict and (section, None) in seen:
                    raise
            seen.add((section, None))
            for key, value in content.items():
                option = self.optionxform(str(key))
                if value is not None:
                    value = str(value)
                if self._strict and (section, option) in seen:
                    raise DuplicateOptionError(section, option, source)
                seen.add((section, option))
                self.set(section, option, value)

    def _read(self, fp: Any, fpname: Any):
        current: Any = None
        secname: Any = None
        optname: Any = None
        indent = 0
        seen: Any = set()
        failed: Any = None
        lineno = 0
        fresh: Any = []                       # the options read now: their values are lists
        if self._allow_unnamed_section:
            secname = UNNAMED_SECTION
            if secname not in self._sections:
                self._new_section(secname)
            current = self._sections[secname]
        for item in fp:
            line: str = item
            lineno += 1
            value = self._without_comment(line)
            if value == "":
                if self._empty_lines_in_values:
                    # a comment is no empty line of the value
                    if line.strip() == "" and current is not None and optname and current[optname] is not None:
                        current[optname].append("")
                else:
                    indent = sys.maxsize
                continue
            depth = len(line) - len(line.lstrip())
            if current is not None and optname and depth > indent:
                if current[optname] is None:
                    raise MultilineContinuationError(fpname, lineno, line)
                current[optname].append(value)
                continue
            indent = depth
            header = _header(value)
            if header is not None:
                secname = header
                if secname in self._sections:
                    if self._strict and secname in seen:
                        raise DuplicateSectionError(secname, fpname, lineno)
                    current = self._sections[secname]
                    seen.add(secname)
                elif secname == self.default_section:
                    current = self._defaults
                else:
                    self._new_section(secname)
                    current = self._sections[secname]
                    seen.add(secname)
                optname = None
                continue
            if current is None:
                raise MissingSectionHeaderError(fpname, lineno, line)
            name, found, text = self._option(value)
            if name == "" or (found == "" and not self._allow_no_value):
                if failed is None:
                    failed = ParsingError(fpname)
                failed.append(lineno, line)
                continue
            optname = self.optionxform(name)
            if self._strict and (secname, optname) in seen:
                raise DuplicateOptionError(secname, optname, fpname, lineno)
            seen.add((secname, optname))
            current[optname] = [text] if found else None
            fresh.append((secname, current, optname))
        for sect, options, name in fresh:
            value_: Any = options[name]
            if isinstance(value_, list):
                value_ = "\n".join(value_).rstrip()
            options[name] = self._interpolation.before_read(self, sect, name, value_)
        if failed is not None:
            raise failed

    def _without_comment(self, line: str) -> str:
        text = line.strip()
        for prefix in self._comment_prefixes:
            if text.startswith(prefix):
                return ""
        cut = len(line)
        for prefix in self._inline_comment_prefixes:
            at = line.find(prefix)
            while at >= 0:
                if at == 0 or line[at - 1].isspace():
                    if at < cut:
                        cut = at
                    break
                at = line.find(prefix, at + 1)
        return line[:cut].strip()

    def _option(self, value: str) -> tuple:
        """name, delimiter, value of an option's line"""
        at = -1
        found = ""
        for d in self._delimiters:
            k = value.find(d)
            if k >= 0 and (at < 0 or k < at):
                at = k
                found = d
        if at < 0:
            return value, "", ""
        return value[:at].rstrip(), found, value[at + len(found):].strip()

    # values

    def _names(self, section: Any, vars: Any) -> dict:
        """every option the section sees: its own, vars before them, the defaults after"""
        own: Any = {}
        if section in self._sections:
            own = self._sections[section]
        elif section != self.default_section:
            raise NoSectionError(section)
        names = dict(self._defaults)
        for key, value in own.items():
            names[key] = value
        if vars:
            for key, value in vars.items():
                if value is not None:
                    value = str(value)
                names[self.optionxform(key)] = value
        return names

    def get(self, section: Any, option: Any, *, raw: Any = False, vars: Any = None,
            fallback: Any = _UNSET) -> Any:
        try:
            names = self._names(section, vars)
        except NoSectionError:
            if fallback is _UNSET:
                raise
            return fallback
        option = self.optionxform(option)
        if option not in names:
            if fallback is _UNSET:
                raise NoOptionError(option, section)
            return fallback
        value: Any = names[option]
        if raw or value is None:
            return value
        return self._interpolation.before_get(self, section, option, value, names)

    def _get_conv(self, section: Any, option: Any, conv: Any, raw: Any = False, vars: Any = None,
                  fallback: Any = _UNSET) -> Any:
        try:
            value = self.get(section, option, raw=raw, vars=vars)
        except (NoSectionError, NoOptionError):
            if fallback is _UNSET:
                raise
            return fallback
        return conv(value)

    def getint(self, section: Any, option: Any, *, raw: Any = False, vars: Any = None,
               fallback: Any = _UNSET) -> Any:
        return self._get_conv(section, option, int, raw, vars, fallback)

    def getfloat(self, section: Any, option: Any, *, raw: Any = False, vars: Any = None,
                 fallback: Any = _UNSET) -> Any:
        return self._get_conv(section, option, float, raw, vars, fallback)

    def getboolean(self, section: Any, option: Any, *, raw: Any = False, vars: Any = None,
                   fallback: Any = _UNSET) -> Any:
        return self._get_conv(section, option, self._convert_to_boolean, raw, vars, fallback)

    def _convert_to_boolean(self, value: Any) -> bool:
        word = value.lower()
        if word not in self.BOOLEAN_STATES:
            raise ValueError("Not a boolean: %s" % value)
        return self.BOOLEAN_STATES[word]

    def items(self, section: Any = _UNSET, raw: Any = False, vars: Any = None) -> list:
        if section is _UNSET:
            return [(name, self._proxies[name]) for name in self.keys()]
        names = self._names(section, None)
        order = list(names)
        if vars:
            for key, value in vars.items():
                names[self.optionxform(key)] = value
        out = []
        for name in order:
            value: Any = names[name]
            if not raw:
                value = self._interpolation.before_get(self, section, name, value, names)
            out.append((name, value))
        return out

    def has_option(self, section: Any, option: Any) -> bool:
        if not section or section == self.default_section:
            return self.optionxform(option) in self._defaults
        if section not in self._sections:
            return False
        name = self.optionxform(option)
        return name in self._sections[section] or name in self._defaults

    def _check(self, section: Any, option: Any, value: Any):
        if not isinstance(section, str) and section is not UNNAMED_SECTION:
            raise TypeError("section names must be strings or UNNAMED_SECTION")
        if not isinstance(option, str):
            raise TypeError("option keys must be strings")
        if not self._allow_no_value or value:
            if not isinstance(value, str):
                raise TypeError("option values must be strings")

    def set(self, section: Any, option: Any, value: Any = None):
        self._store(section, option, value)

    def _store(self, section: Any, option: Any, value: Any):
        if value:
            value = self._interpolation.before_set(self, section, option, value)
        where: Any = None
        if not section or section == self.default_section:
            where = self._defaults
        elif section in self._sections:
            where = self._sections[section]
        else:
            raise NoSectionError(section)
        where[self.optionxform(option)] = value

    def remove_option(self, section: Any, option: Any) -> bool:
        where: Any = None
        if not section or section == self.default_section:
            where = self._defaults
        elif section in self._sections:
            where = self._sections[section]
        else:
            raise NoSectionError(section)
        option = self.optionxform(option)
        if option not in where:
            return False
        del where[option]
        return True

    def remove_section(self, section: Any) -> bool:
        if section not in self._sections:
            return False
        del self._sections[section]
        del self._proxies[section]
        return True

    def write(self, fp: Any, space_around_delimiters: Any = True):
        d: str = self._delimiters[0]
        if space_around_delimiters:
            d = " " + d + " "
        if self._defaults:
            self._write_section(fp, self.default_section, self._defaults, d)
        if UNNAMED_SECTION in self._sections and self._sections[UNNAMED_SECTION]:
            self._write_section(fp, UNNAMED_SECTION, self._sections[UNNAMED_SECTION], d)
        for section in self._sections:
            if section is not UNNAMED_SECTION:
                self._write_section(fp, section, self._sections[section], d)

    def _write_section(self, fp: Any, section: Any, options: Any, delimiter: str):
        if section is not UNNAMED_SECTION:
            fp.write("[" + str(section) + "]\n")
        for key, item in options.items():
            value: Any = self._interpolation.before_write(self, section, key, item)
            if value is not None or not self._allow_no_value:
                fp.write(key + delimiter + str(value).replace("\n", "\n\t") + "\n")
            else:
                fp.write(key + "\n")
        fp.write("\n")


class ConfigParser(RawConfigParser):
    """RawConfigParser with %(name)s values, whose option values are str only."""

    def _default_interpolation(self) -> Any:
        return BasicInterpolation()

    def set(self, section: Any, option: Any, value: Any = None):
        self._check("", option, value)
        self._store(section, option, value)

    def add_section(self, section: Any):
        self._check(section, "", "")
        RawConfigParser.add_section(self, section)

    def _read_defaults(self, defaults: Any):
        plain = self._interpolation
        self._interpolation = Interpolation()
        try:
            self.read_dict({self.default_section: defaults})
        finally:
            self._interpolation = plain


class SectionProxy:
    """One section of a parser, as a mapping."""

    def __init__(self, parser: Any, name: Any):
        self._parser: Any = parser
        self._name: Any = name

    def __repr__(self):
        return "<Section: %s>" % (self._name,)

    @property
    def parser(self):
        return self._parser

    @property
    def name(self):
        return self._name

    def _options(self) -> list:
        if self._name != self._parser.default_section:
            return self._parser.options(self._name)
        return list(self._parser.defaults())

    def __getitem__(self, key: Any) -> Any:
        if not self._parser.has_option(self._name, key):
            raise KeyError(key)
        return self._parser.get(self._name, key)

    def __setitem__(self, key: Any, value: Any):
        self._parser._check("", key, value)
        self._parser.set(self._name, key, value)

    def __delitem__(self, key: Any):
        if not (self._parser.has_option(self._name, key) and
                self._parser.remove_option(self._name, key)):
            raise KeyError(key)

    def __contains__(self, key: Any) -> bool:
        return self._parser.has_option(self._name, key)

    def __len__(self) -> int:
        return len(self._options())

    def __iter__(self):
        return iter(self._options())

    def __eq__(self, other: Any) -> bool:
        return _same_mapping(self, other)

    def __hash__(self):
        return id(self)

    def keys(self) -> list:
        return self._options()

    def values(self) -> list:
        return [self[key] for key in self._options()]

    def items(self) -> list:
        return [(key, self[key]) for key in self._options()]

    def get(self, option: Any, fallback: Any = None, *, raw: Any = False, vars: Any = None,
            _impl: Any = None, **kwargs) -> Any:
        if _impl is not None:
            return _impl(self._name, option, raw=raw, vars=vars, fallback=fallback)
        return self._parser.get(self._name, option, raw=raw, vars=vars, fallback=fallback)

    def getint(self, option: Any, fallback: Any = None, *, raw: Any = False, vars: Any = None) -> Any:
        return self._parser.getint(self._name, option, raw=raw, vars=vars, fallback=fallback)

    def getfloat(self, option: Any, fallback: Any = None, *, raw: Any = False, vars: Any = None) -> Any:
        return self._parser.getfloat(self._name, option, raw=raw, vars=vars, fallback=fallback)

    def getboolean(self, option: Any, fallback: Any = None, *, raw: Any = False, vars: Any = None) -> Any:
        return self._parser.getboolean(self._name, option, raw=raw, vars=vars, fallback=fallback)

    def _conv(self, conv: Any, option: Any, fallback: Any = None, raw: Any = False, vars: Any = None) -> Any:
        return self._parser._get_conv(self._name, option, conv, raw, vars, fallback)

    def pop(self, key: Any, default: Any = _UNSET) -> Any:
        if key not in self:
            if default is _UNSET:
                raise KeyError(key)
            return default
        value = self[key]
        del self[key]
        return value

    def popitem(self) -> tuple:
        for key in self._options():
            value = self[key]
            del self[key]
            return key, value
        raise KeyError

    def clear(self):
        while True:
            try:
                self.popitem()
            except KeyError:
                return

    def update(self, other: Any = (), **more):
        pairs: Any = other.items() if hasattr(other, "items") else other
        for key, value in pairs:
            self[key] = value
        for key, value in more.items():
            self[key] = value

    def setdefault(self, key: Any, default: Any = None) -> Any:
        if key not in self:
            self[key] = default
        return self[key]


class ConverterMapping:
    """The converters of a parser: `list` makes parser.getlist()."""

    def __init__(self, parser: Any):
        self._parser: Any = parser
        self._data: Any = {"boolean": parser._convert_to_boolean, "float": float, "int": int}

    def __getitem__(self, key: Any) -> Any:
        return self._data[key]

    def __setitem__(self, key: Any, value: Any):
        self._data[key] = value
        parser = self._parser

        def getter(section: Any, option: Any, raw: Any = False, vars: Any = None,
                   fallback: Any = _UNSET) -> Any:
            return parser._get_conv(section, option, value, raw, vars, fallback)
        setattr(parser, "get" + key, getter)
        for name in parser.keys():
            _add_getter(parser[name], key, value)

    def __delitem__(self, key: Any):
        del self._data[key]
        if hasattr(self._parser, "get" + key):
            delattr(self._parser, "get" + key)

    def __contains__(self, key: Any) -> bool:
        return key in self._data

    def __iter__(self):
        return iter(list(self._data))

    def __len__(self) -> int:
        return len(self._data)

    def keys(self) -> list:
        return list(self._data)

    def items(self) -> list:
        return list(self._data.items())


def _add_getter(proxy: Any, key: str, conv: Any):
    def getter(option: Any, fallback: Any = None, raw: Any = False, vars: Any = None) -> Any:
        return proxy._conv(conv, option, fallback, raw, vars)
    setattr(proxy, "get" + key, getter)


def _lines(text: str) -> list:
    out = text.split("\n")
    last = out.pop()
    lines = [line + "\n" for line in out]
    if last:
        lines.append(last)
    return lines


def _header(value: str) -> Any:
    if not value.startswith("["):
        return None
    end = value.rfind("]")
    if end < 2:
        return None
    return value[1:end]


def _same_mapping(a: Any, b: Any) -> bool:
    if a is b:
        return True
    if not hasattr(b, "keys"):
        return False
    names = list(a.keys())
    if len(names) != len(list(b.keys())):
        return False
    for name in names:
        if name not in b or a[name] != b[name]:
            return False
    return True
