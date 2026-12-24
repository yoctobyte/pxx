# SPDX-License-Identifier: 0BSD
"""Command-line options, the way before argparse."""
import os
import sys
from typing import Any

SUPPRESS_HELP = "SUPPRESSHELP"
SUPPRESS_USAGE = "SUPPRESSUSAGE"
NO_DEFAULT = ("NO", "DEFAULT")

_TYPED = ("store", "append", "callback")
_WHAT = {"int": "integer", "long": "integer", "float": "floating-point", "complex": "complex"}


class OptParseError(Exception):
    def __init__(self, msg):
        self.msg = msg

    def __str__(self):
        return self.msg


class OptionError(OptParseError):
    def __init__(self, msg, option: Any):
        self.msg = msg
        self.option_id = str(option)

    def __str__(self):
        return "option %s: %s" % (self.option_id, self.msg) if self.option_id else self.msg


class OptionConflictError(OptionError):
    pass


class OptionValueError(OptParseError):
    pass


class BadOptionError(OptParseError):
    def __init__(self, opt_str):
        self.opt_str = opt_str

    def __str__(self):
        return "no such option: %s" % self.opt_str


class AmbiguousOptionError(BadOptionError):
    def __init__(self, opt_str, possibilities):
        self.opt_str = opt_str
        self.possibilities = possibilities

    def __str__(self):
        return "ambiguous option: %s (%s?)" % (self.opt_str, ", ".join(self.possibilities))


class Values:
    def __init__(self, defaults=None):
        if defaults:
            for k in defaults:
                setattr(self, k, defaults[k])

    def __str__(self):
        return str(self.__dict__)

    def __repr__(self):
        return "<Values at 0x%x: %s>" % (id(self), str(self.__dict__))

    def __eq__(self, other: Any):
        if isinstance(other, Values):
            return self.__dict__ == other.__dict__
        if isinstance(other, dict):
            return self.__dict__ == other
        return NotImplemented

    def ensure_value(self, attr, value: Any):
        if getattr(self, attr, None) is None:
            setattr(self, attr, value)
        return getattr(self, attr)


def _to_int(s: str):
    t = s.lower().lstrip("+-")
    base = 10
    if t[:2] == "0x":
        base = 16
    elif t[:2] == "0b":
        base = 2
    elif t[:1] == "0" and len(t) > 1:
        base = 8
    n = int(t[2:] if base in (2, 16) else t, base)
    return -n if s[:1] == "-" else n


class Option:
    TYPES = ("string", "int", "long", "float", "complex", "choice")
    ACTIONS = ("store", "store_const", "store_true", "store_false", "append", "append_const",
               "count", "callback", "help", "version")

    def __init__(self, *opts, action: Any = None, type: Any = None, dest: Any = None,
                 default: Any = NO_DEFAULT, nargs: Any = None, const: Any = None,
                 choices: Any = None, callback: Any = None, callback_args: Any = None,
                 callback_kwargs: Any = None, help: Any = None, metavar: Any = None):
        self._short_opts = []
        self._long_opts = []
        self.option_strings = [o for o in opts if o]
        if not self.option_strings:
            raise TypeError("at least one option string must be supplied")
        for o in self.option_strings:
            if len(o) < 2:
                raise OptionError("invalid option string %r: must be at least two characters long" % o, self)
            if len(o) == 2:
                if not (o[0] == "-" and o[1] != "-"):
                    raise OptionError("invalid short option string %r: must be of the form -x, "
                                      "(x any non-dash char)" % o, self)
                self._short_opts.append(o)
            else:
                if not (o[0:2] == "--" and o[2] != "-"):
                    raise OptionError("invalid long option string %r: must start with --, "
                                      "followed by non-dash" % o, self)
                self._long_opts.append(o)
        self.action = action or "store"
        if self.action not in Option.ACTIONS:
            raise OptionError("invalid action: %r" % (self.action,), self)
        if isinstance(type, str) or type is None:
            self.type = "string" if type == "str" else type
        else:
            self.type = type.__name__
            if self.type == "str":
                self.type = "string"
        if self.type is None:
            if self.action in ("store", "append"):
                self.type = "choice" if choices is not None else "string"
        else:
            if self.type not in Option.TYPES:
                raise OptionError("invalid option type: %r" % (self.type,), self)
            if self.action not in _TYPED:
                raise OptionError("must not supply a type for action %r" % (self.action,), self)
        if self.type == "choice":
            if choices is None:
                raise OptionError("must supply a list of choices for type 'choice'", self)
        elif choices is not None:
            raise OptionError("must not supply choices for type %r" % (self.type,), self)
        self.choices = choices
        self.dest = dest
        takes = self.action in ("store", "append") or self.type is not None
        if self.dest is None and (takes or self.action in (
                "store_const", "store_true", "store_false", "append_const", "count")):
            if self._long_opts:
                self.dest = self._long_opts[0][2:].replace("-", "_")
            else:
                self.dest = self._short_opts[0][1]
        if const is not None and self.action not in ("store_const", "append_const"):
            raise OptionError("'const' must not be supplied for action %r" % (self.action,), self)
        self.const = const
        self.nargs = nargs
        if self.type is not None:
            if self.nargs is None:
                self.nargs = 1
        elif nargs is not None:
            raise OptionError("'nargs' must not be supplied for action %r" % (self.action,), self)
        if self.action == "callback":
            if not callable(callback):
                raise OptionError("callback not callable: %r" % (callback,), self)
        elif callback is not None:
            raise OptionError("callback supplied (%r) for non-callback option" % (callback,), self)
        self.callback = callback
        self.callback_args = callback_args
        self.callback_kwargs = callback_kwargs
        self.default = default
        self.help = help
        self.metavar = metavar
        self.container = None

    def __str__(self):
        return "/".join(self._short_opts + self._long_opts)

    def takes_value(self):
        return self.type is not None

    def get_opt_string(self):
        return self._long_opts[0] if self._long_opts else self._short_opts[0]

    def check_value(self, opt, value: Any):
        if self.type == "choice":
            if value in self.choices:
                return value
            raise OptionValueError("option %s: invalid choice: %r (choose from %s)" % (
                opt, value, ", ".join([repr(c) for c in self.choices])))
        if self.type in ("string", None):
            return value
        try:
            if self.type in ("int", "long"):
                return _to_int(value)
            if self.type == "float":
                return float(value)
            return complex(value)
        except ValueError:
            pass
        raise OptionValueError("option %s: invalid %s value: %r" % (opt, _WHAT[self.type], value))

    def convert_value(self, opt, value: Any):
        if value is None:
            return None
        if self.nargs == 1:
            return self.check_value(opt, value)
        return tuple([self.check_value(opt, v) for v in value])

    def process(self, opt, value: Any, values: Any, parser: Any):
        value = self.convert_value(opt, value)
        dest = self.dest
        a = self.action
        if a == "store":
            setattr(values, dest, value)
        elif a == "store_const":
            setattr(values, dest, self.const)
        elif a == "store_true":
            setattr(values, dest, True)
        elif a == "store_false":
            setattr(values, dest, False)
        elif a == "append":
            values.ensure_value(dest, []).append(value)
        elif a == "append_const":
            values.ensure_value(dest, []).append(self.const)
        elif a == "count":
            setattr(values, dest, values.ensure_value(dest, 0) + 1)
        elif a == "callback":
            args = self.callback_args or ()
            kwargs = self.callback_kwargs or {}
            self.callback(self, opt, value, parser, *args, **kwargs)
        elif a == "help":
            parser.print_help()
            parser.exit()
        elif a == "version":
            parser.print_version()
            parser.exit()
        return 1


def make_option(*opts, **attrs):
    return Option(*opts, **attrs)


def _wrap(text, width):
    lines = []
    line = ""
    for word in text.split():
        while len(word) > width:
            room = width - len(line) - 1 if line else width
            if room < 1:
                lines.append(line)
                line = ""
                room = width
            line = line + " " + word[:room] if line else word[:room]
            word = word[room:]
            lines.append(line)
            line = ""
        if not word:
            continue
        if line and len(line) + 1 + len(word) > width:
            lines.append(line)
            line = word
        else:
            line = line + " " + word if line else word
    if line:
        lines.append(line)
    return lines


class HelpFormatter:
    """What the help looks like; IndentedHelpFormatter and TitledHelpFormatter."""

    def __init__(self, indent_increment=2, max_help_position=24, width=None, short_first=1):
        self.indent_increment = indent_increment
        if width is None:
            try:
                width = int(os.environ["COLUMNS"])
            except (KeyError, ValueError):
                width = 80
            width -= 2
        self.width = width
        self.max_help_position = min(max_help_position, max(width - 20, indent_increment * 2))
        self.help_position = self.max_help_position
        self.help_width = max(width - self.max_help_position, 11)
        self.current_indent = 0
        self.level = 0
        self.short_first = short_first
        self.default_tag = "%default"
        self.option_strings = {}

    def indent(self):
        self.current_indent += self.indent_increment
        self.level += 1

    def dedent(self):
        self.current_indent -= self.indent_increment
        self.level -= 1

    def format_usage(self, usage):
        return "Usage: %s\n" % usage

    def format_heading(self, heading):
        return "%s%s:\n" % (" " * self.current_indent, heading)

    def _format_text(self, text):
        width = max(self.width - self.current_indent, 11)
        pad = " " * self.current_indent
        return "\n".join([pad + s for s in _wrap(text, width)])

    def format_description(self, description):
        return self._format_text(description) + "\n" if description else ""

    def format_epilog(self, epilog):
        return "\n" + self._format_text(epilog) + "\n" if epilog else ""

    def format_option_strings(self, option: Any):
        if option.takes_value():
            metavar = option.metavar or option.dest.upper()
            short = [o + " " + metavar for o in option._short_opts]
            long = [o + "=" + metavar for o in option._long_opts]
        else:
            short = option._short_opts
            long = option._long_opts
        return ", ".join(short + long if self.short_first else long + short)

    def store_option_strings(self, parser: Any):
        self.indent()
        longest = 0
        for opt in parser.option_list:
            s = self.format_option_strings(opt)
            self.option_strings[id(opt)] = s
            longest = max(longest, len(s) + self.current_indent)
        self.indent()
        for group in parser.option_groups:
            for opt in group.option_list:
                s = self.format_option_strings(opt)
                self.option_strings[id(opt)] = s
                longest = max(longest, len(s) + self.current_indent)
        self.dedent()
        self.dedent()
        self.help_position = min(longest + 2, self.max_help_position)
        self.help_width = max(self.width - self.help_position, 11)

    def expand_default(self, option: Any, parser: Any):
        text = option.help
        if parser is None or "%default" not in text:
            return text
        value = parser.defaults.get(option.dest)
        if value is NO_DEFAULT or value is None:
            value = "none"
        return text.replace("%default", str(value))

    def format_option(self, option: Any, parser: Any):
        opts = self.option_strings[id(option)]
        width = self.help_position - self.current_indent - 2
        pad = " " * self.current_indent
        if len(opts) > width:
            out = pad + opts + "\n"
            first = self.help_position
        else:
            out = pad + opts.ljust(width) + "  "
            first = 0
        if option.help:
            lines = _wrap(self.expand_default(option, parser), self.help_width)
            for i in range(len(lines)):
                out += " " * (self.help_position if i else first) + lines[i] + "\n"
        elif out[-1:] != "\n":
            out += "\n"
        return out


class IndentedHelpFormatter(HelpFormatter):
    pass


class TitledHelpFormatter(HelpFormatter):
    def __init__(self, indent_increment=0, max_help_position=24, width=None, short_first=0):
        super().__init__(indent_increment, max_help_position, width, short_first)

    def format_usage(self, usage):
        return self.format_heading("Usage") + "\n%s\n" % usage

    def format_heading(self, heading):
        return "%s\n%s\n" % (heading, "=-"[self.level] * len(heading))


class OptionContainer:
    def __init__(self, description=None):
        self.option_list = []
        self.option_groups = []
        self._short_opt = {}
        self._long_opt = {}
        self.defaults = {}
        self.conflict_handler = "error"
        self.description = description

    def set_conflict_handler(self, handler):
        if handler not in ("error", "resolve"):
            raise ValueError("invalid conflict_resolution value %r" % (handler,))
        self.conflict_handler = handler

    def set_description(self, description):
        self.description = description

    def get_description(self):
        return self.description

    def _owner(self):
        return self

    def _check_conflict(self, option: Any):
        clash = []
        for o in option._short_opts:
            if o in self._short_opt:
                clash.append((o, self._short_opt[o]))
        for o in option._long_opts:
            if o in self._long_opt:
                clash.append((o, self._long_opt[o]))
        if not clash:
            return
        if self.conflict_handler == "error":
            raise OptionConflictError("conflicting option string(s): %s" % (
                ", ".join([c[0] for c in clash])), option)
        for o, other in clash:
            if o[:2] == "--":
                other._long_opts.remove(o)
                del self._long_opt[o]
            else:
                other._short_opts.remove(o)
                del self._short_opt[o]
            if not (other._short_opts or other._long_opts):
                holder = other.container
                holder.option_list = [x for x in holder.option_list if x is not other]

    def add_option(self, *args, **kwargs):
        if len(args) == 1 and not kwargs and isinstance(args[0], Option):
            option = args[0]
        elif args and isinstance(args[0], str):
            option = Option(*args, **kwargs)
        else:
            raise TypeError("invalid arguments")
        self._check_conflict(option)
        self.option_list.append(option)
        option.container = self
        for o in option._short_opts:
            self._short_opt[o] = option
        for o in option._long_opts:
            self._long_opt[o] = option
        if option.dest is not None:
            if option.default is not NO_DEFAULT:
                self.defaults[option.dest] = option.default
            elif option.dest not in self.defaults:
                self.defaults[option.dest] = None
        return option

    def add_options(self, option_list):
        for option in option_list:
            self.add_option(option)

    def get_option(self, opt_str):
        return self._short_opt.get(opt_str) or self._long_opt.get(opt_str)

    def has_option(self, opt_str):
        return opt_str in self._short_opt or opt_str in self._long_opt

    def remove_option(self, opt_str):
        option = self.get_option(opt_str)
        if option is None:
            raise ValueError("no such option %r" % opt_str)
        for o in option._short_opts:
            del self._short_opt[o]
        for o in option._long_opts:
            del self._long_opt[o]
        holder = option.container
        holder.option_list = [x for x in holder.option_list if x is not option]

    def _format_options(self, formatter: Any, parser: Any):
        out = ""
        for option in self.option_list:
            if option.help != SUPPRESS_HELP:
                out += formatter.format_option(option, parser)
        return out


class OptionGroup(OptionContainer):
    def __init__(self, parser: Any, title, description=None):
        super().__init__(description)
        self.parser = parser
        self.title = title
        self._short_opt = parser._short_opt
        self._long_opt = parser._long_opt
        self.defaults = parser.defaults
        self.conflict_handler = parser.conflict_handler

    def set_title(self, title):
        self.title = title

    def format_help(self, formatter: Any):
        out = formatter.format_heading(self.title)
        formatter.indent()
        parts = []
        if self.description:
            parts.append(formatter.format_description(self.description))
        body = self._format_options(formatter, self.parser)
        if body:
            parts.append(body)
        out += "\n".join(parts)
        formatter.dedent()
        return out


class OptionParser(OptionContainer):
    def __init__(self, usage=None, option_list=None, option_class=None, version=None,
                 conflict_handler="error", description=None, formatter: Any = None,
                 add_help_option=True, prog=None, epilog=None):
        super().__init__(description)
        self.set_conflict_handler(conflict_handler)
        self.set_usage(usage)
        self.prog = prog
        self.version = version
        self.allow_interspersed_args = True
        self.process_default_values = True
        self.formatter = formatter if formatter is not None else IndentedHelpFormatter()
        self.epilog = epilog
        self.rargs = None
        self.largs = None
        self.values = None
        if option_list:
            self.add_options(option_list)
        if version:
            self.add_option("--version", action="version",
                            help="show program's version number and exit")
        if add_help_option:
            self.add_option("-h", "--help", action="help", help="show this help message and exit")

    def set_usage(self, usage):
        if usage is None:
            self.usage = "%prog [options]"
        elif usage == SUPPRESS_USAGE:
            self.usage = None
        elif usage.lower().startswith("usage: "):
            self.usage = usage[7:]
        else:
            self.usage = usage

    def enable_interspersed_args(self):
        self.allow_interspersed_args = True

    def disable_interspersed_args(self):
        self.allow_interspersed_args = False

    def set_process_default_values(self, process):
        self.process_default_values = process

    def set_default(self, dest, value: Any):
        self.defaults[dest] = value

    def set_defaults(self, **kwargs):
        self.defaults.update(kwargs)

    def get_default_values(self):
        out = dict(self.defaults)
        if self.process_default_values:
            for option in self._every_option():
                v = out.get(option.dest)
                if isinstance(v, str) and option.dest is not None:
                    out[option.dest] = option.check_value(option.get_opt_string(), v)
        return Values(out)

    def _every_option(self):
        out = list(self.option_list)
        for g in self.option_groups:
            out.extend(g.option_list)
        return out

    def add_option_group(self, *args, **kwargs):
        if args and isinstance(args[0], str):
            group = OptionGroup(self, *args, **kwargs)
        elif len(args) == 1 and not kwargs:
            group = args[0]
            if not isinstance(group, OptionGroup):
                raise TypeError("not an OptionGroup instance: %r" % (group,))
            if group.parser is not self:
                raise ValueError("invalid OptionGroup (wrong parser)")
        else:
            raise TypeError("invalid arguments")
        self.option_groups.append(group)
        return group

    def get_option_group(self, opt_str):
        option = self.get_option(opt_str)
        if option is not None and option.container is not self:
            return option.container
        return None

    def check_values(self, values: Any, args):
        return values, args

    def parse_args(self, args=None, values: Any = None):
        self.rargs = sys.argv[1:] if args is None else list(args)
        self.largs = []
        self.values = self.get_default_values() if values is None else values
        try:
            self._process_args()
        except (BadOptionError, OptionValueError) as err:
            self.error(str(err))
        return self.check_values(self.values, self.largs + self.rargs)

    def _process_args(self):
        while self.rargs:
            arg = self.rargs[0]
            if arg == "--":
                del self.rargs[0]
                return
            if arg[0:2] == "--":
                self._process_long_opt()
            elif arg[:1] == "-" and len(arg) > 1:
                self._process_short_opts()
            elif self.allow_interspersed_args:
                self.largs.append(arg)
                del self.rargs[0]
            else:
                return

    def _take(self, option: Any, opt):
        n = option.nargs
        if len(self.rargs) < n:
            if n == 1:
                self.error("%s option requires 1 argument" % opt)
            else:
                self.error("%s option requires %d arguments" % (opt, n))
        if n == 1:
            return self.rargs.pop(0)
        value = tuple(self.rargs[0:n])
        del self.rargs[0:n]
        return value

    def _match_long_opt(self, opt):
        if opt in self._long_opt:
            return opt
        found = [o for o in self._long_opt if o.startswith(opt)]
        if len(found) == 1:
            return found[0]
        if not found:
            raise BadOptionError(opt)
        found.sort()
        raise AmbiguousOptionError(opt, found)

    def _process_long_opt(self):
        arg = self.rargs.pop(0)
        given = False
        opt = arg
        if "=" in arg:
            opt, rest = arg.split("=", 1)
            self.rargs.insert(0, rest)
            given = True
        opt = self._match_long_opt(opt)
        option = self._long_opt[opt]
        value = None
        if option.takes_value():
            value = self._take(option, opt)
        elif given:
            self.error("%s option does not take a value" % opt)
        option.process(opt, value, self.values, self)

    def _process_short_opts(self):
        arg = self.rargs.pop(0)
        i = 1
        while i < len(arg):
            opt = "-" + arg[i]
            option = self._short_opt.get(opt)
            i += 1
            if option is None:
                raise BadOptionError(opt)
            value = None
            stop = False
            if option.takes_value():
                if i < len(arg):
                    self.rargs.insert(0, arg[i:])
                    stop = True
                value = self._take(option, opt)
            option.process(opt, value, self.values, self)
            if stop:
                return

    def get_prog_name(self):
        return os.path.basename(sys.argv[0]) if self.prog is None else self.prog

    def expand_prog_name(self, s):
        return s.replace("%prog", self.get_prog_name())

    def get_description(self):
        return self.expand_prog_name(self.description) if self.description else self.description

    def exit(self, status=0, msg=None):
        if msg:
            sys.stderr.write(msg)
        sys.exit(status)

    def error(self, msg):
        self.print_usage(sys.stderr)
        self.exit(2, "%s: error: %s\n" % (self.get_prog_name(), msg))

    def get_usage(self):
        if self.usage:
            return self.formatter.format_usage(self.expand_prog_name(self.usage))
        return ""

    def print_usage(self, file: Any = None):
        if self.usage:
            print(self.get_usage(), file=sys.stdout if file is None else file)

    def get_version(self):
        return self.expand_prog_name(self.version) if self.version else ""

    def print_version(self, file: Any = None):
        if self.version:
            print(self.get_version(), file=sys.stdout if file is None else file)

    def format_option_help(self):
        f = self.formatter
        f.store_option_strings(self)
        out = f.format_heading("Options")
        f.indent()
        body = self._format_options(f, self)
        if body:
            out += body + "\n"
        for group in self.option_groups:
            out += group.format_help(f) + "\n"
        f.dedent()
        return out[:-1]

    def format_help(self):
        out = ""
        if self.usage:
            out += self.get_usage() + "\n"
        if self.description:
            out += self.formatter.format_description(self.get_description()) + "\n"
        out += self.format_option_help()
        return out + self.formatter.format_epilog(self.epilog)

    def print_help(self, file: Any = None):
        (sys.stdout if file is None else file).write(self.format_help())
