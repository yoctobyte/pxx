# SPDX-License-Identifier: 0BSD
"""mimic_argparse -- Python's `argparse`.

Reached as `import argparse` through the NilPy import resolver's `mimic_`
fallback.

A command line is classified into a pattern of 'O' (option), 'A' (argument) and
'-' ('--'), and positionals are matched against that pattern greedily with
backtracking, as CPython's regular expressions do; a run of empty trailing
matches is deferred when an option follows, which is what lets
`node add --pro 3 Tux` bind `Tux` to the optional positional after the option.

Messages, usage and help are CPython 3.14's, byte for byte: people read these,
and test/test_nilpy_argparse_* compare them with python3. Where this differs,
knowingly:
  * no colour. 3.14 colours help and errors on a terminal; a pipe gets plain
    text from both, and that is what the tests compare.
  * the width is $COLUMNS, else 80, as CPython's on a pipe. On a terminal
    CPython asks the tty for its width; this does not.
  * of HelpFormatter's private methods, those that programs override are here
    under their own names (_split_lines, _fill_text, _get_help_string,
    _format_action_invocation, _format_args, _metavar_formatter,
    _get_default_metavar_for_optional and _for_positional, _format_usage,
    _format_action, _format_text, _iter_indented_subactions).
"""

import os
import sys
import textwrap
from typing import Any

import _pxxattr

SUPPRESS = "==SUPPRESS=="
OPTIONAL = "?"
ZERO_OR_MORE = "*"
ONE_OR_MORE = "+"
PARSER = "A..."
REMAINDER = "..."


def _terminal_width():
    cols = os.environ.get("COLUMNS", "")
    if cols.isdigit() and int(cols) > 0:
        return int(cols)
    return 80


# -- help ------------------------------------------------------------------


class _Section:
    def __init__(self, parent: Any, heading: Any, indent: int):
        self.parent = parent
        self.heading = heading
        self.indent = indent
        self.items = []         # (kind, value), in the order they were added


class HelpFormatter:
    def __init__(self, prog, indent_increment=2, max_help_position=24, width: Any = None,
                 color: Any = False):
        if width is None:
            width = _terminal_width() - 2
        self._prog = prog
        self._indent_increment = indent_increment
        self._width = width
        self._max_help_position = min(max_help_position,
                                      max(width - 20, indent_increment * 2))
        self._current_indent = 0
        self._level = 0
        self._action_max_length = 0
        self._root_section = _Section(None, None, 0)
        self._current_section: Any = self._root_section

    def _set_color(self, color):
        pass

    def _indent(self):
        self._current_indent = self._current_indent + self._indent_increment
        self._level = self._level + 1

    def _dedent(self):
        self._current_indent = self._current_indent - self._indent_increment
        self._level = self._level - 1

    # what a caller builds a help text from

    def start_section(self, heading):
        self._indent()
        section = _Section(self._current_section, heading, self._current_indent)
        self._current_section.items.append(("section", section))
        self._current_section = section

    def end_section(self):
        self._current_section = self._current_section.parent
        self._dedent()

    def add_text(self, text):
        if text is not None and text != SUPPRESS:
            self._current_section.items.append(("text", text))

    def add_usage(self, usage, actions, groups, prefix: Any = None):
        if usage is None or usage != SUPPRESS:
            self._current_section.items.append(("usage", (usage, list(actions), groups, prefix)))

    def add_argument(self, action: Any):
        if action.help == SUPPRESS:
            return
        lengths = [len(self._format_action_invocation(action)) + self._current_indent]
        self._indent()
        for sub in self._iter_indented_subactions(action):
            lengths.append(len(self._format_action_invocation(sub)) + self._current_indent)
        self._dedent()
        self._action_max_length = max(self._action_max_length, max(lengths))
        self._current_section.items.append(("action", action))

    def add_arguments(self, actions):
        for action in actions:
            self.add_argument(action)

    def format_help(self):
        help = self._section_text(self._root_section)
        if help:
            while "\n\n\n" in help:
                help = help.replace("\n\n\n", "\n\n")
            help = help.strip("\n") + "\n"
        return help

    def _section_text(self, section: Any):
        saved = self._current_indent
        self._current_indent = section.indent
        parts = []
        for kind, value in section.items:
            if kind == "text":
                parts.append(self._format_text(value))
            elif kind == "usage":
                usage, actions, groups, prefix = value
                parts.append(self._format_usage(usage, actions, groups, prefix))
            elif kind == "action":
                parts.append(self._format_action(value))
            else:
                parts.append(self._section_text(value))
        self._current_indent = saved
        body = ""
        for part in parts:
            if part and part != SUPPRESS:
                body = body + part
        if section.parent is None or not body:
            return body
        heading = ""
        if section.heading is not None and section.heading != SUPPRESS:
            heading = " " * (section.indent - self._indent_increment) + str(section.heading) + ":\n"
        return "\n" + heading + body + "\n"

    def _format_text(self, text):
        if "%(prog)" in text:
            text = text % {"prog": self._prog}
        text_width = max(self._width - self._current_indent, 11)
        return self._fill_text(text, text_width, " " * self._current_indent) + "\n\n"

    # usage

    def _format_usage(self, usage, actions, groups, prefix):
        if prefix is None:
            prefix = "usage: "
        if usage is not None:
            return prefix + usage % {"prog": self._prog} + "\n\n"
        prog = str(self._prog)
        optionals = []
        positionals = []
        for action in actions:
            if action.option_strings:
                optionals.append(action)
            else:
                positionals.append(action)
        opt_parts = []
        pos_parts = []
        for action, part in self._usage_parts(optionals + positionals, groups):
            if action.option_strings:
                opt_parts.append(part)
            else:
                pos_parts.append(part)
        usage = " ".join([prog] + opt_parts + pos_parts)
        text_width = self._width - self._current_indent
        if len(prefix) + len(usage) > text_width:
            if len(prefix) + len(prog) <= 0.75 * text_width:
                indent = " " * (len(prefix) + len(prog) + 1)
                if opt_parts:
                    lines = _get_lines([prog] + opt_parts, indent, text_width, prefix)
                    lines = lines + _get_lines(pos_parts, indent, text_width, None)
                elif pos_parts:
                    lines = _get_lines([prog] + pos_parts, indent, text_width, prefix)
                else:
                    lines = [prog]
            else:
                indent = " " * len(prefix)
                lines = _get_lines(opt_parts + pos_parts, indent, text_width, None)
                if len(lines) > 1:
                    lines = _get_lines(opt_parts, indent, text_width, None) + \
                        _get_lines(pos_parts, indent, text_width, None)
                lines = [prog] + lines
            usage = "\n".join(lines)
        return prefix + usage + "\n\n"

    def _usage_parts(self, actions, groups):
        # (action, its text) for each visible action;
        # a mutually exclusive group whose members stand together goes in brackets
        parts = []
        i = 0
        while i < len(actions):
            whole = None
            for group in groups:
                n = len(group._group_actions)
                if n > 0 and group._group_actions == actions[i:i + n]:
                    whole = group
                    break
            if whole is None:
                if actions[i].help != SUPPRESS:
                    parts.append((actions[i], self._usage_part(actions[i], False)))
                i = i + 1
                continue
            members = []
            shown = []
            for action in whole._group_actions:
                if action.help != SUPPRESS:
                    shown.append(action)
                    members.append(self._usage_part(action, True))
            if members:
                if not whole.required:
                    members[0] = "[" + members[0]
                    members[-1] = members[-1] + "]"
                elif len(members) > 1:
                    members[0] = "(" + members[0]
                    members[-1] = members[-1] + ")"
                last = len(members) - 1
                for k in range(last + 1):
                    parts.append((shown[k], members[k] + (" |" if k < last else "")))
            i = i + len(whole._group_actions)
        return parts

    def _usage_part(self, action: Any, in_group):
        if not action.option_strings:
            part = self._format_args(action, self._get_default_metavar_for_positional(action))
            if in_group and part[:1] == "[" and part[-1:] == "]":
                part = part[1:-1]
            return part
        if action.nargs == 0:
            part = action.format_usage()
        else:
            part = action.option_strings[0] + " " + \
                self._format_args(action, self._get_default_metavar_for_optional(action))
        if not action.required and not in_group:
            part = "[" + part + "]"
        return part

    # one argument

    def _format_action(self, action: Any):
        help_position = min(self._action_max_length + 2, self._max_help_position)
        help_width = max(self._width - help_position, 11)
        action_width = help_position - self._current_indent - 2
        indent = " " * self._current_indent
        header = self._format_action_invocation(action)
        if not action.help:
            out = indent + header + "\n"
        else:
            if len(header) <= action_width:
                out = indent + header + " " * (action_width - len(header)) + "  "
                first = 0
            else:
                out = indent + header + "\n"
                first = help_position
            lines = []
            if action.help.strip():
                help_text = self._expand_help(action)
                if help_text:
                    lines = self._split_lines(help_text, help_width)
            if lines:
                out = out + " " * first + lines[0] + "\n"
                for line in lines[1:]:
                    out = out + " " * help_position + line + "\n"
            elif not out.endswith("\n"):
                out = out + "\n"
        self._indent()
        for sub in self._iter_indented_subactions(action):
            out = out + self._format_action(sub)
        self._dedent()
        return out

    def _format_action_invocation(self, action: Any):
        if not action.option_strings:
            default = self._get_default_metavar_for_positional(action)
            return " ".join(self._metavars(action, default, 1))
        if action.nargs == 0:
            return ", ".join(action.option_strings)
        default = self._get_default_metavar_for_optional(action)
        return ", ".join(action.option_strings) + " " + self._format_args(action, default)

    def _metavars(self, action: Any, default_metavar, n):
        # the n names that stand for an argument's values
        if action.metavar is not None:
            result = action.metavar
        elif action.choices is not None:
            result = "{" + ",".join(_strs(action.choices)) + "}"
        else:
            result = default_metavar
        if isinstance(result, tuple):
            return list(result)
        return [str(result)] * n

    def _metavar_formatter(self, action, default_metavar):
        def names(n):
            return tuple(self._metavars(action, default_metavar, n))
        return names

    def _format_args(self, action: Any, default_metavar):
        n = action.nargs
        if n is None:
            return _fits(self._metavars(action, default_metavar, 1), 1)[0]
        if n == OPTIONAL:
            return "[" + _fits(self._metavars(action, default_metavar, 1), 1)[0] + "]"
        if n == ZERO_OR_MORE:
            names = self._metavars(action, default_metavar, 1)
            if len(names) == 2:
                return "[" + names[0] + " [" + names[1] + " ...]]"
            return "[" + names[0] + " ...]"
        if n == ONE_OR_MORE:
            names = _fits(self._metavars(action, default_metavar, 2), 2)
            return names[0] + " [" + names[1] + " ...]"
        if n == REMAINDER:
            return "..."
        if n == PARSER:
            return _fits(self._metavars(action, default_metavar, 1), 1)[0] + " ..."
        if n == SUPPRESS:
            return ""
        if not isinstance(n, int):
            raise ValueError("invalid nargs value")
        return " ".join(_fits(self._metavars(action, default_metavar, n), n))

    def _expand_help(self, action: Any):
        help_string = self._get_help_string(action)
        if "%" not in help_string:
            return help_string
        params = {"prog": self._prog}
        for name, value in action._get_kwargs():
            if name == "choices" and value is not None:
                params[name] = ", ".join(_strs(value))
            elif value is None or value != SUPPRESS:
                if name == "type" and value is not None:
                    params[name] = _type_name(value)
                else:
                    params[name] = value
        return help_string % params

    def _iter_indented_subactions(self, action: Any):
        return action._get_subactions()

    def _split_lines(self, text, width):
        return textwrap.wrap(" ".join(text.split()), width)

    def _fill_text(self, text, width, indent):
        return textwrap.fill(" ".join(text.split()), width, initial_indent=indent,
                             subsequent_indent=indent)

    def _get_help_string(self, action: Any):
        return action.help

    def _get_default_metavar_for_optional(self, action: Any):
        return action.dest.upper()

    def _get_default_metavar_for_positional(self, action: Any):
        return action.dest


class RawDescriptionHelpFormatter(HelpFormatter):
    def _fill_text(self, text, width, indent):
        return "".join([indent + line for line in text.splitlines(keepends=True)])


class RawTextHelpFormatter(RawDescriptionHelpFormatter):
    def _split_lines(self, text, width):
        return text.splitlines()


class ArgumentDefaultsHelpFormatter(HelpFormatter):
    def _get_help_string(self, action: Any):
        help = action.help
        if help is None:
            help = ""
        if "%(default)" not in help:
            if action.default is None or action.default != SUPPRESS:
                if action.option_strings or action.nargs == OPTIONAL or action.nargs == ZERO_OR_MORE:
                    help = help + " (default: %(default)s)"
        return help


class MetavarTypeHelpFormatter(HelpFormatter):
    def _get_default_metavar_for_optional(self, action: Any):
        return _type_name(action.type)

    def _get_default_metavar_for_positional(self, action: Any):
        return _type_name(action.type)


def _strs(values):
    return [str(v) for v in values]


def _fits(names, n):
    if len(names) != n:
        raise ValueError("length of metavar tuple does not match nargs")
    return names


def _get_lines(parts, indent, text_width, prefix):
    lines = []
    line = []
    indent_length = len(indent)
    if prefix is not None:
        line_len = len(prefix) - 1
    else:
        line_len = indent_length - 1
    for part in parts:
        if line_len + 1 + len(part) > text_width and line:
            lines.append(indent + " ".join(line))
            line = []
            line_len = indent_length - 1
        line.append(part)
        line_len = line_len + len(part) + 1
    if line:
        lines.append(indent + " ".join(line))
    if prefix is not None and lines:
        lines[0] = lines[0][indent_length:]
    return lines


def _type_name(conv):
    try:
        return conv.__name__
    except AttributeError:
        return repr(conv)


# -- errors and results ----------------------------------------------------


def _get_action_name(argument: Any):
    if argument is None:
        return None
    if argument.option_strings:
        return "/".join(argument.option_strings)
    if argument.metavar is not None and argument.metavar != SUPPRESS:
        if isinstance(argument.metavar, tuple):
            names = list(argument.metavar)
            if argument.nargs == ZERO_OR_MORE and len(names) == 2:
                return names[0] + "[, " + names[1] + "]"
            if argument.nargs == ONE_OR_MORE:
                return names[0] + "[, " + names[1] + "]"
            return ", ".join(names)
        return argument.metavar
    if argument.dest is not None and argument.dest != SUPPRESS:
        return argument.dest
    if argument.choices is not None:
        return "{" + ",".join(_strs(argument.choices)) + "}"
    return None


class ArgumentError(Exception):
    def __init__(self, argument, message):
        Exception.__init__(self, message)
        self.argument_name = _get_action_name(argument)
        self.message = message

    def __str__(self):
        if self.argument_name is None:
            return self.message
        return "argument " + self.argument_name + ": " + self.message


class ArgumentTypeError(Exception):
    pass


class Namespace:
    def __init__(self, **kwargs):
        object.__setattr__(self, "_values", {})
        for k in kwargs:
            self._values[k] = kwargs[k]

    def __setattr__(self, name, value):
        self._values[name] = value

    def __delattr__(self, name):
        if name not in self._values:
            raise AttributeError("'Namespace' object has no attribute '" + name + "'")
        del self._values[name]

    def __getattr__(self, name):
        if name in self._values:
            return self._values[name]
        raise AttributeError("'Namespace' object has no attribute '" + name + "'")

    def __contains__(self, key):
        return key in self._values

    def __eq__(self, other):
        if not isinstance(other, Namespace):
            return False
        return self._values == other._values

    def __repr__(self):
        parts = []
        odd = {}
        for k in self._values:
            if k.isidentifier():
                parts.append(k + "=" + repr(self._values[k]))
            else:
                odd[k] = self._values[k]
        if odd:
            parts.append("**" + repr(odd))
        return "Namespace(" + ", ".join(parts) + ")"

    def __pxxvars__(self):
        return self._values


class FileType:
    """What `type=argparse.FileType("w")` opens an argument with."""

    def __init__(self, mode: Any = "r", bufsize=-1, encoding: Any = None, errors: Any = None):
        self._mode = mode
        self._bufsize = bufsize
        self._encoding = encoding
        self._errors = errors

    def __call__(self, string):
        if string == "-":
            if "r" in self._mode:
                return os.fdopen(0, self._mode)
            if "w" in self._mode or "a" in self._mode or "x" in self._mode:
                sys.stdout.flush()
                return os.fdopen(1, self._mode)
            raise ValueError("argument \"-\" with mode " + repr(self._mode))
        try:
            return open(string, self._mode, encoding=self._encoding, errors=self._errors)
        except OSError as e:
            raise ArgumentTypeError("can't open '" + string + "': " + str(e))

    def __repr__(self):
        parts = [repr(self._mode)]
        if self._bufsize != -1:
            parts.append(repr(self._bufsize))
        if self._encoding is not None:
            parts.append("encoding=" + repr(self._encoding))
        if self._errors is not None:
            parts.append("errors=" + repr(self._errors))
        return "FileType(" + ", ".join(parts) + ")"


# -- actions ---------------------------------------------------------------


class Action:
    def __init__(self, option_strings, dest, nargs: Any = None, const: Any = None,
                 default: Any = None, type: Any = None, choices: Any = None,
                 required: Any = False, help: Any = None, metavar: Any = None,
                 deprecated: Any = False):
        self.option_strings = option_strings
        self.dest = dest
        self.nargs = nargs
        self.const = const
        self.default = default
        self.type = type
        self.choices = choices
        self.required = required
        self.help = help
        self.metavar = metavar
        self.deprecated = deprecated
        self.container = None

    def _get_kwargs(self):
        return [("option_strings", self.option_strings), ("dest", self.dest),
                ("nargs", self.nargs), ("const", self.const), ("default", self.default),
                ("type", self.type), ("choices", self.choices),
                ("required", self.required), ("help", self.help),
                ("metavar", self.metavar), ("deprecated", self.deprecated)]

    def __repr__(self):
        parts = []
        for name, value in self._get_kwargs():
            parts.append(name + "=" + repr(value))
        return type(self).__name__ + "(" + ", ".join(parts) + ")"

    def format_usage(self):
        return self.option_strings[0]

    def _get_subactions(self):
        return []

    def __call__(self, parser, namespace, values, option_string: Any = None):
        raise NotImplementedError(".__call__() not defined")


class _StoreAction(Action):
    def __init__(self, option_strings, dest, nargs: Any = None, const: Any = None,
                 default: Any = None, type: Any = None, choices: Any = None,
                 required: Any = False, help: Any = None, metavar: Any = None,
                 deprecated: Any = False):
        if nargs == 0:
            raise ValueError("nargs for store actions must be != 0; if you have nothing"
                             " to store, actions such as store true or store const may"
                             " be more appropriate")
        if const is not None and nargs != OPTIONAL:
            raise ValueError("nargs must be '?' to supply const")
        super().__init__(option_strings, dest, nargs, const, default, type, choices,
                         required, help, metavar, deprecated)

    def __call__(self, parser, namespace, values, option_string: Any = None):
        setattr(namespace, self.dest, values)


class _StoreConstAction(Action):
    def __init__(self, option_strings, dest, const: Any = None, default: Any = None,
                 required: Any = False, help: Any = None, metavar: Any = None,
                 deprecated: Any = False):
        super().__init__(option_strings, dest, 0, const, default, None, None, required,
                         help, metavar, deprecated)

    def __call__(self, parser, namespace, values, option_string: Any = None):
        setattr(namespace, self.dest, self.const)


class _StoreTrueAction(_StoreConstAction):
    def __init__(self, option_strings, dest, default: Any = False, required: Any = False,
                 help: Any = None, deprecated: Any = False):
        super().__init__(option_strings, dest, True, default, required, help, None, deprecated)


class _StoreFalseAction(_StoreConstAction):
    def __init__(self, option_strings, dest, default: Any = True, required: Any = False,
                 help: Any = None, deprecated: Any = False):
        super().__init__(option_strings, dest, False, default, required, help, None, deprecated)


class BooleanOptionalAction(Action):
    def __init__(self, option_strings, dest, default: Any = None, required: Any = False,
                 help: Any = None, deprecated: Any = False):
        names = []
        for s in option_strings:
            names.append(s)
            if s.startswith("--"):
                if s.startswith("--no-"):
                    raise ValueError("invalid option name " + repr(s) +
                                     " for BooleanOptionalAction")
                names.append("--no-" + s[2:])
        super().__init__(names, dest, 0, None, default, None, None, required, help, None,
                         deprecated)

    def __call__(self, parser, namespace, values, option_string: Any = None):
        if option_string in self.option_strings:
            setattr(namespace, self.dest, not option_string.startswith("--no-"))

    def format_usage(self):
        return " | ".join(self.option_strings)


def _copy_items(items):
    if items is None:
        return []
    return list(items)


class _AppendAction(Action):
    def __init__(self, option_strings, dest, nargs: Any = None, const: Any = None,
                 default: Any = None, type: Any = None, choices: Any = None,
                 required: Any = False, help: Any = None, metavar: Any = None,
                 deprecated: Any = False):
        if nargs == 0:
            raise ValueError("nargs for append actions must be != 0; if arg strings are"
                             " not supplying the value to append, the append const"
                             " action may be more appropriate")
        if const is not None and nargs != OPTIONAL:
            raise ValueError("nargs must be '?' to supply const")
        super().__init__(option_strings, dest, nargs, const, default, type, choices,
                         required, help, metavar, deprecated)

    def __call__(self, parser, namespace, values, option_string: Any = None):
        items = _copy_items(_pxxattr.attr_or(namespace, self.dest, None))
        items.append(values)
        setattr(namespace, self.dest, items)


class _ExtendAction(_AppendAction):
    def __call__(self, parser, namespace, values, option_string: Any = None):
        items = _copy_items(_pxxattr.attr_or(namespace, self.dest, None))
        items.extend(values)
        setattr(namespace, self.dest, items)


class _AppendConstAction(Action):
    def __init__(self, option_strings, dest, const: Any = None, default: Any = None,
                 required: Any = False, help: Any = None, metavar: Any = None,
                 deprecated: Any = False):
        super().__init__(option_strings, dest, 0, const, default, None, None, required,
                         help, metavar, deprecated)

    def __call__(self, parser, namespace, values, option_string: Any = None):
        items = _copy_items(_pxxattr.attr_or(namespace, self.dest, None))
        items.append(self.const)
        setattr(namespace, self.dest, items)


class _CountAction(Action):
    def __init__(self, option_strings, dest, default: Any = None, required: Any = False,
                 help: Any = None, deprecated: Any = False):
        super().__init__(option_strings, dest, 0, None, default, None, None, required, help,
                         None, deprecated)

    def __call__(self, parser, namespace, values, option_string: Any = None):
        count = _pxxattr.attr_or(namespace, self.dest, None)
        if count is None:
            count = 0
        setattr(namespace, self.dest, count + 1)


class _HelpAction(Action):
    def __init__(self, option_strings, dest: Any = SUPPRESS, default: Any = SUPPRESS,
                 help: Any = None, deprecated: Any = False):
        super().__init__(option_strings, dest, 0, None, default, None, None, False, help,
                         None, deprecated)

    def __call__(self, parser: Any, namespace, values, option_string: Any = None):
        parser.print_help()
        parser.exit()


class _VersionAction(Action):
    def __init__(self, option_strings, version: Any = None, dest: Any = SUPPRESS,
                 default: Any = SUPPRESS, help: Any = None, deprecated: Any = False):
        if help is None:
            help = "show program's version number and exit"
        super().__init__(option_strings, dest, 0, None, default, None, None, False, help,
                         None, deprecated)
        self.version = version

    def __call__(self, parser: Any, namespace, values, option_string: Any = None):
        version = self.version
        if version is None:
            version = parser.version
        formatter: Any = parser._get_formatter()
        formatter.add_text(version)
        sys.stdout.write(formatter.format_help())
        parser.exit()


class _ChoicesPseudoAction(Action):
    """A subcommand's line in the help."""

    def __init__(self, name, aliases, help):
        metavar = name
        if aliases:
            metavar = name + " (" + ", ".join(aliases) + ")"
        super().__init__([], name, None, None, None, None, None, False, help, metavar)


class _SubParsersAction(Action):
    def __init__(self, option_strings, prog, parser_class, dest: Any = SUPPRESS,
                 required: Any = False, help: Any = None, metavar: Any = None):
        self._prog_prefix = prog
        self._parser_class: Any = parser_class
        self._name_parser_map = {}
        self._choices_actions = []
        self._deprecated = []
        super().__init__(option_strings, dest, PARSER, None, None, None,
                         self._name_parser_map, required, help, metavar)

    def add_parser(self, name, **kwargs):
        deprecated = kwargs.pop("deprecated", False)
        if kwargs.get("prog") is None:
            kwargs["prog"] = str(self._prog_prefix) + " " + name
        aliases = tuple(kwargs.pop("aliases", ()))
        if name in self._name_parser_map:
            raise ValueError("conflicting subparser: " + name)
        for alias in aliases:
            if alias in self._name_parser_map:
                raise ValueError("conflicting subparser alias: " + alias)
        choice = None
        if "help" in kwargs:
            choice = _ChoicesPseudoAction(name, aliases, kwargs.pop("help"))
            self._choices_actions.append(choice)
        make: Any = self._parser_class
        parser: Any = make(**kwargs)
        self._name_parser_map[name] = parser
        for alias in aliases:
            self._name_parser_map[alias] = parser
        if deprecated:
            self._deprecated.append(name)
            self._deprecated.extend(aliases)
        return parser

    def _get_subactions(self):
        return self._choices_actions

    def __call__(self, parser: Any, namespace, values, option_string: Any = None):
        name = values[0]
        if self.dest != SUPPRESS:
            setattr(namespace, self.dest, name)
        if name not in self._name_parser_map:
            raise ArgumentError(self, "unknown parser " + repr(name) + " (choices: " +
                                ", ".join(self._name_parser_map) + ")")
        sub: Any = self._name_parser_map[name]
        if name in self._deprecated:
            parser._warning("command '" + name + "' is deprecated")
        subns, extras = sub.parse_known_args(values[1:], None)
        found = vars(subns)
        for k in found:
            setattr(namespace, k, found[k])
        parser._sub_extras.extend(extras)


def _action_class(kind):
    if kind is None or kind == "store":
        return _StoreAction
    if kind == "store_const":
        return _StoreConstAction
    if kind == "store_true":
        return _StoreTrueAction
    if kind == "store_false":
        return _StoreFalseAction
    if kind == "append":
        return _AppendAction
    if kind == "append_const":
        return _AppendConstAction
    if kind == "count":
        return _CountAction
    if kind == "help":
        return _HelpAction
    if kind == "version":
        return _VersionAction
    if kind == "extend":
        return _ExtendAction
    if kind == "parsers":
        return _SubParsersAction
    return None


# -- parsers and groups ----------------------------------------------------


def _is_negative_number(s):
    # '^-\d+$|^-\d*\.\d+$', and 3.14's `-1e5`, `-0x1F`, `-1_000`
    if len(s) < 2 or s[0] != "-" or not (s[1].isdigit() or s[1] == "."):
        return False
    try:
        int(s, 0)
        return True
    except ValueError:
        pass
    try:
        float(s)
        return True
    except ValueError:
        pass
    return s[1:].isdigit()


class _ActionsContainer:
    def __init__(self, description, prefix_chars, argument_default, conflict_handler):
        self.description = description
        self.argument_default = argument_default
        self.prefix_chars = prefix_chars
        self.conflict_handler = conflict_handler
        if conflict_handler != "error" and conflict_handler != "resolve":
            raise ValueError("invalid conflict_resolution value: " + repr(conflict_handler))
        self._registered = {}
        self._types = {}
        self._actions = []
        self._option_string_actions = {}
        self._action_groups = []
        self._mutually_exclusive_groups = []
        self._defaults = {}
        self._negative_options = [False]    # shared with the groups

    def register(self, registry_name, value, object):
        if registry_name == "action":
            self._registered[value] = object
        else:
            self._types[value] = object

    def set_defaults(self, **kwargs):
        for k in kwargs:
            self._defaults[k] = kwargs[k]
        for action in self._actions:
            if action.dest in kwargs:
                action.default = kwargs[action.dest]

    def get_default(self, dest):
        for action in self._actions:
            if action.dest == dest and action.default is not None:
                return action.default
        return self._defaults.get(dest, None)

    def add_argument(self, *args, **kwargs):
        chars = self.prefix_chars
        if not args or len(args) == 1 and args[0][:1] not in chars:
            if args and "dest" in kwargs:
                raise TypeError("dest supplied twice for positional argument,"
                                " did you mean metavar?")
            kwargs = self._get_positional_kwargs(*args, **kwargs)
        else:
            kwargs = self._get_optional_kwargs(*args, **kwargs)
        if "default" not in kwargs:
            dest = kwargs["dest"]
            if dest in self._defaults:
                kwargs["default"] = self._defaults[dest]
            elif self.argument_default is not None:
                kwargs["default"] = self.argument_default
        kind = kwargs.pop("action", None)
        cls: Any = None
        if kind is None or isinstance(kind, str):
            if kind in self._registered:
                cls = self._registered[kind]
            else:
                cls = _action_class(kind)
        else:
            cls = kind
        if cls is None:
            raise ValueError("unknown action " + repr(kind))
        action: Any = cls(**kwargs)
        if not action.option_strings and action.nargs == 0:
            raise ValueError("action " + repr(kind) + " is not valid for positional arguments")
        conv = action.type
        if conv is not None and not isinstance(conv, str) and not callable(conv):
            raise TypeError(repr(conv) + " is not callable")
        if conv is FileType:
            raise TypeError(repr(conv) + " is a FileType class object, instance of it"
                            " must be passed")
        self._check_help(action)
        return self._add_action(action)

    def _check_help(self, action: Any):
        formatter: Any = HelpFormatter("")
        formatter._format_args(action, "")

    def add_argument_group(self, title: Any = None, description: Any = None,
                           prefix_chars: Any = None, argument_default: Any = None,
                           conflict_handler: Any = None):
        group = _ArgumentGroup(self, title, description, prefix_chars, argument_default,
                               conflict_handler)
        self._action_groups.append(group)
        return group

    def add_mutually_exclusive_group(self, required: Any = False):
        group = _MutuallyExclusiveGroup(self, required)
        self._mutually_exclusive_groups.append(group)
        return group

    def _add_action(self, action: Any):
        self._check_conflict(action)
        self._actions.append(action)
        action.container = self
        for s in action.option_strings:
            self._option_string_actions[s] = action
            if _is_negative_number(s):
                self._negative_options[0] = True
        return action

    def _remove_action(self, action: Any):
        self._actions.remove(action)

    def _add_container_actions(self, container: Any):
        # parents=
        by_title = {}
        for group in self._action_groups:
            by_title[group.title] = group
        where = []                       # (action, the group here)
        for group in container._action_groups:
            if group.title not in by_title:
                by_title[group.title] = self.add_argument_group(
                    title=group.title, description=group.description,
                    conflict_handler=group.conflict_handler)
            for action in group._group_actions:
                where.append((action, by_title[group.title]))
        for group in container._mutually_exclusive_groups:
            target: Any = self
            if group._container is not container:
                target = by_title[group._container.title]
            mutex = target.add_mutually_exclusive_group(required=group.required)
            for action in group._group_actions:
                where.append((action, mutex))
        for action in container._actions:
            target = self
            for known, group in where:
                if known is action:
                    target = group
            target._add_action(action)

    def _get_positional_kwargs(self, dest, **kwargs):
        if "required" in kwargs:
            raise TypeError("'required' is an invalid argument for positionals")
        nargs = kwargs.get("nargs")
        if nargs == 0:
            raise ValueError("nargs for positionals must be != 0")
        kwargs["required"] = not (nargs == OPTIONAL or nargs == ZERO_OR_MORE or
                                  nargs == REMAINDER or nargs == SUPPRESS)
        kwargs["dest"] = dest
        kwargs["option_strings"] = []
        return kwargs

    def _get_optional_kwargs(self, *args, **kwargs):
        option_strings = []
        long_name = None
        for s in args:
            if s[:1] == "" or s[0] not in self.prefix_chars:
                raise ValueError("invalid option string " + repr(s) +
                                 ": must start with a character " + repr(self.prefix_chars))
            option_strings.append(s)
            if long_name is None and len(s) > 2 and s[1] in self.prefix_chars:
                long_name = s
        dest = kwargs.pop("dest", None)
        if dest is None:
            if long_name is None:
                long_name = option_strings[0]
            dest = long_name.lstrip(self.prefix_chars)
            if not dest:
                raise TypeError("dest= is required for options like " + repr(args[0]))
            dest = dest.replace("-", "_")
        kwargs["dest"] = dest
        kwargs["option_strings"] = option_strings
        return kwargs

    def _check_conflict(self, action: Any):
        clashes = []
        for s in action.option_strings:
            if s in self._option_string_actions:
                clashes.append(s)
        if not clashes:
            return
        if self.conflict_handler == "error":
            word = "string"
            if len(clashes) > 1:
                word = "strings"
            raise ArgumentError(action, "conflicting option " + word + ": " + ", ".join(clashes))
        for s in clashes:
            other: Any = self._option_string_actions[s]
            other.option_strings.remove(s)
            del self._option_string_actions[s]
            if not other.option_strings:
                other.container._remove_action(other)


class _ArgumentGroup(_ActionsContainer):
    def __init__(self, container: Any, title: Any = None, description: Any = None,
                 prefix_chars: Any = None, argument_default: Any = None,
                 conflict_handler: Any = None):
        if prefix_chars is None:
            prefix_chars = container.prefix_chars
        if argument_default is None:
            argument_default = container.argument_default
        if conflict_handler is None:
            conflict_handler = container.conflict_handler
        super().__init__(description, prefix_chars, argument_default, conflict_handler)
        self.title = title
        self._group_actions = []
        self._container = container
        self._registered = container._registered
        self._types = container._types
        self._actions = container._actions
        self._option_string_actions = container._option_string_actions
        self._defaults = container._defaults
        self._negative_options = container._negative_options
        self._mutually_exclusive_groups = container._mutually_exclusive_groups

    def _add_action(self, action: Any):
        action = super()._add_action(action)
        self._group_actions.append(action)
        return action

    def _remove_action(self, action: Any):
        super()._remove_action(action)
        self._group_actions.remove(action)

    def add_argument_group(self, title: Any = None, description: Any = None,
                           prefix_chars: Any = None, argument_default: Any = None,
                           conflict_handler: Any = None):
        raise ValueError("argument groups cannot be nested")


class _MutuallyExclusiveGroup(_ArgumentGroup):
    def __init__(self, container: Any, required: Any = False):
        super().__init__(container)
        self.required = required
        self._container = container

    def _add_action(self, action: Any):
        if action.required:
            raise ValueError("mutually exclusive arguments must be optional")
        added = self._container._add_action(action)
        self._group_actions.append(added)
        return added

    def _remove_action(self, action: Any):
        self._container._remove_action(action)
        self._group_actions.remove(action)

    def add_mutually_exclusive_group(self, required: Any = False):
        raise ValueError("mutually exclusive groups cannot be nested")


class ArgumentParser(_ActionsContainer):
    def __init__(self, prog: Any = None, usage: Any = None, description: Any = None,
                 epilog: Any = None, parents: Any = [], formatter_class: Any = HelpFormatter,
                 prefix_chars: Any = "-", fromfile_prefix_chars: Any = None,
                 argument_default: Any = None, conflict_handler: Any = "error",
                 add_help: Any = True, allow_abbrev: Any = True, exit_on_error: Any = True,
                 suggest_on_error: Any = False, color: Any = True):
        super().__init__(description, prefix_chars, argument_default, conflict_handler)
        if prog is None:
            prog = os.path.basename(sys.argv[0]) if sys.argv else "python"
        self.prog = prog
        self.usage = usage
        self.epilog = epilog
        self.formatter_class: Any = formatter_class
        self.fromfile_prefix_chars = fromfile_prefix_chars
        self.add_help = add_help
        self.allow_abbrev = allow_abbrev
        self.exit_on_error = exit_on_error
        self.suggest_on_error = suggest_on_error
        self.color = color
        self._sub_extras = []
        self._positionals: Any = self.add_argument_group("positional arguments")
        self._optionals: Any = self.add_argument_group("options")
        self._subparsers: Any = None
        if add_help:
            dash = "-"
            if "-" not in prefix_chars:
                dash = prefix_chars[0]
            self.add_argument(dash + "h", dash + dash + "help", action="help",
                              default=SUPPRESS, help="show this help message and exit")
        for parent in parents:
            if not isinstance(parent, ArgumentParser):
                raise TypeError("parents must be a list of ArgumentParser")
            self._add_container_actions(parent)
            for k in parent._defaults:
                self._defaults[k] = parent._defaults[k]

    def __repr__(self):
        parts = []
        for name in ("prog", "usage", "description", "formatter_class", "conflict_handler",
                     "add_help"):
            parts.append(name + "=" + repr(_pxxattr.attr(self, name)))
        return type(self).__name__ + "(" + ", ".join(parts) + ")"

    def add_subparsers(self, **kwargs):
        if self._subparsers is not None:
            raise ValueError("cannot have multiple subparser arguments")
        title = kwargs.pop("title", None)
        description = kwargs.pop("description", None)
        if title is not None or description is not None:
            if title is None:
                title = "subcommands"
            self._subparsers = self.add_argument_group(title, description)
        else:
            self._subparsers = self._positionals
        if kwargs.get("prog") is None:
            formatter: Any = self._get_formatter()
            positionals = [a for a in self._actions if not a.option_strings]
            formatter.add_usage(None, positionals, self._mutually_exclusive_groups, "")
            kwargs["prog"] = formatter.format_help().strip()
        if "parser_class" not in kwargs:
            kwargs["parser_class"] = type(self)
        cls: Any = kwargs.pop("action", None)
        if cls is None or isinstance(cls, str):
            cls = _SubParsersAction
        kwargs["option_strings"] = []
        action: Any = cls(**kwargs)
        self._check_help(action)
        self._subparsers._add_action(action)
        return action

    def _add_action(self, action: Any):
        if action.option_strings:
            self._optionals._add_action(action)
        else:
            self._positionals._add_action(action)
        return action

    def _get_optional_actions(self):
        return [a for a in self._actions if a.option_strings]

    def _get_positional_actions(self):
        return [a for a in self._actions if not a.option_strings]

    # -- parsing -----------------------------------------------------------

    def parse_args(self, args: Any = None, namespace: Any = None):
        namespace, extras = self.parse_known_args(args, namespace)
        if extras:
            message = "unrecognized arguments: " + " ".join(extras)
            if self.exit_on_error:
                self.error(message)
            else:
                raise ArgumentError(None, message)
        return namespace

    def parse_known_args(self, args: Any = None, namespace: Any = None):
        return self._parse_known(args, namespace, False)

    def parse_intermixed_args(self, args: Any = None, namespace: Any = None):
        namespace, extras = self.parse_known_intermixed_args(args, namespace)
        if extras:
            message = "unrecognized arguments: " + " ".join(extras)
            if self.exit_on_error:
                self.error(message)
            else:
                raise ArgumentError(None, message)
        return namespace

    def parse_known_intermixed_args(self, args: Any = None, namespace: Any = None):
        for a in self._get_positional_actions():
            if a.nargs == PARSER or a.nargs == REMAINDER:
                raise TypeError("parse_intermixed_args: positional arg with nargs=" +
                                a.nargs)
        return self._parse_known(args, namespace, True)

    def _parse_known(self, args, namespace: Any, intermixed):
        if args is None:
            args = sys.argv[1:]
        else:
            args = list(args)
        if namespace is None:
            namespace = Namespace()
        for a in self._actions:
            if a.dest != SUPPRESS and not _pxxattr.has_attr(namespace, a.dest):
                if a.default is None or a.default != SUPPRESS:
                    setattr(namespace, a.dest, a.default)
        for k in self._defaults:
            if not _pxxattr.has_attr(namespace, k):
                setattr(namespace, k, self._defaults[k])
        extras = []
        saved = self._sub_extras
        self._sub_extras = extras
        try:
            if self.fromfile_prefix_chars is not None:
                args = self._read_args_from_files(args)
            _Parse(self, args, namespace, extras).run(intermixed)
        except ArgumentError as err:
            self._sub_extras = saved
            if not self.exit_on_error:
                raise
            self.error(str(err))
        self._sub_extras = saved
        return namespace, extras

    def _read_args_from_files(self, arg_strings):
        out = []
        for s in arg_strings:
            if not s or s[0] not in self.fromfile_prefix_chars:
                out.append(s)
                continue
            try:
                f = open(s[1:])
                text = f.read()
                f.close()
            except OSError as err:
                raise ArgumentError(None, str(err))
            more = []
            for line in text.splitlines():
                for arg in self.convert_arg_line_to_args(line):
                    more.append(arg)
            out.extend(self._read_args_from_files(more))
        return out

    def convert_arg_line_to_args(self, arg_line):
        return [arg_line]

    def _parse_optional(self, arg_string):
        # None: an argument. Else a list of (action, option_string, sep,
        # explicit_arg), where action None is an unknown option
        if not arg_string:
            return None
        if arg_string[0] not in self.prefix_chars:
            return None
        if arg_string in self._option_string_actions:
            return [(self._option_string_actions[arg_string], arg_string, None, None)]
        if len(arg_string) == 1:
            return None
        option_string, sep, explicit_arg = arg_string.partition("=")
        if sep and option_string in self._option_string_actions:
            return [(self._option_string_actions[option_string], option_string, sep,
                     explicit_arg)]
        tuples = self._get_option_tuples(arg_string)
        if tuples:
            return tuples
        if _is_negative_number(arg_string):
            if not self._negative_options[0]:
                return None
        if " " in arg_string:
            return None
        return [(None, arg_string, None, None)]

    def _get_option_tuples(self, option_string):
        result = []
        option_prefix, sep, explicit_arg = option_string.partition("=")
        if not sep:
            sep = None
            explicit_arg = None
        if option_string[1] in self.prefix_chars:
            if self.allow_abbrev:
                for s in self._option_string_actions:
                    if s.startswith(option_prefix):
                        result.append((self._option_string_actions[s], s, sep, explicit_arg))
        else:
            short_prefix = option_string[:2]
            short_explicit = option_string[2:]
            for s in self._option_string_actions:
                if s == short_prefix:
                    result.append((self._option_string_actions[s], s, "", short_explicit))
                elif self.allow_abbrev and s.startswith(option_prefix):
                    result.append((self._option_string_actions[s], s, sep, explicit_arg))
        return result

    def _get_value(self, action: Any, arg_string):
        conv = action.type
        if isinstance(conv, str) and conv in self._types:
            conv = self._types[conv]
        if conv is None:
            return arg_string
        try:
            return conv(arg_string)
        except ArgumentTypeError as err:
            raise ArgumentError(action, str(err))
        except (TypeError, ValueError):
            raise ArgumentError(action, "invalid " + _type_name(conv) + " value: " +
                                repr(arg_string))

    def _check_value(self, action: Any, value):
        choices = action.choices
        if choices is None or value in choices:
            return
        message = "invalid choice: " + repr(str(value))
        if self.suggest_on_error and isinstance(value, str):
            import difflib
            near = difflib.get_close_matches(value, _strs(choices), 1)
            if near:
                message = message + ", maybe you meant '" + near[0] + "'?"
        raise ArgumentError(action, message + " (choose from " +
                            ", ".join(_strs(choices)) + ")")

    def _get_values(self, action: Any, arg_strings):
        nargs = action.nargs
        if nargs == PARSER:
            value = [self._get_value(action, arg_strings[0])] + arg_strings[1:]
            self._check_value(action, value[0])
            return value
        if not arg_strings and nargs == OPTIONAL:
            if action.option_strings:
                value = action.const
            else:
                value = action.default
            if isinstance(value, str) and value != SUPPRESS:
                value = self._get_value(action, value)
            return value
        if not arg_strings and nargs == ZERO_OR_MORE and not action.option_strings:
            if action.default is not None:
                return action.default
            return []
        if len(arg_strings) == 1 and (nargs is None or nargs == OPTIONAL):
            value = self._get_value(action, arg_strings[0])
            self._check_value(action, value)
            return value
        if nargs == SUPPRESS:
            return SUPPRESS
        value = [self._get_value(action, s) for s in arg_strings]
        if nargs != REMAINDER:
            for v in value:
                self._check_value(action, v)
        return value

    # -- output ------------------------------------------------------------

    def _get_formatter(self):
        make: Any = self.formatter_class
        if make is None:
            make = HelpFormatter
        return make(self.prog)

    def format_usage(self):
        formatter: Any = self._get_formatter()
        formatter.add_usage(self.usage, self._actions, self._mutually_exclusive_groups)
        return formatter.format_help()

    def format_help(self):
        formatter: Any = self._get_formatter()
        formatter.add_usage(self.usage, self._actions, self._mutually_exclusive_groups)
        formatter.add_text(self.description)
        for group in self._action_groups:
            formatter.start_section(group.title)
            formatter.add_text(group.description)
            formatter.add_arguments(group._group_actions)
            formatter.end_section()
        formatter.add_text(self.epilog)
        return formatter.format_help()

    # the default streams are named at the write: a stream held in a variable
    # is a bare descriptor here
    def print_usage(self, file: Any = None):
        if file is None:
            sys.stdout.write(self.format_usage())
        else:
            file.write(self.format_usage())

    def print_help(self, file: Any = None):
        if file is None:
            sys.stdout.write(self.format_help())
        else:
            file.write(self.format_help())

    def _warning(self, message):
        sys.stderr.write(self.prog + ": warning: " + message + "\n")

    def exit(self, status=0, message: Any = None):
        if message:
            sys.stderr.write(message)
        sys.exit(status)

    def error(self, message):
        sys.stderr.write(self.format_usage())
        self.exit(2, self.prog + ": error: " + message + "\n")


class _Parse:
    """One parse of one parser over one argument list: CPython's
    _parse_known_args, with its closures as methods."""

    def __init__(self, parser: Any, arg_strings, namespace: Any, extras):
        self.p = parser
        self.arg_strings = arg_strings
        self.ns = namespace
        self.extras = extras
        self.seen = []
        self.seen_non_default = []
        self.positionals = []
        for a in parser._actions:
            if not a.option_strings:
                self.positionals.append(a)
        # classify: 'O' option, 'A' argument, '-' the '--' marker
        self.warned = []
        self.option_indices = {}
        pattern = []
        i = 0
        after_dashes = False
        for s in arg_strings:
            if after_dashes:
                pattern.append("A")
            elif s == "--":
                pattern.append("-")
                after_dashes = True
            else:
                tuples = parser._parse_optional(s)
                if tuples is None:
                    pattern.append("A")
                else:
                    self.option_indices[i] = tuples
                    pattern.append("O")
            i = i + 1
        self.pattern = "".join(pattern)

    def take_action(self, action: Any, argument_strings, option_string=None):
        self.seen.append(action)
        values = self.p._get_values(action, argument_strings)
        # only a value that is not the default conflicts
        if values is not action.default:
            self.seen_non_default.append(action)
            for group in self.p._mutually_exclusive_groups:
                if action not in group._group_actions:
                    continue
                for other in group._group_actions:
                    if other is not action and other in self.seen_non_default:
                        raise ArgumentError(action, "not allowed with argument " +
                                            str(_get_action_name(other)))
        if values is None or values != SUPPRESS:
            action(self.p, self.ns, values, option_string)

    def warn_deprecated(self, action: Any, option_string):
        if action.deprecated and option_string not in self.warned:
            self.warned.append(option_string)
            if action.option_strings:
                self.p._warning("option '" + option_string + "' is deprecated")
            else:
                self.p._warning("argument '" + option_string + "' is deprecated")

    def consume_optional(self, start_index):
        tuples = self.option_indices[start_index]
        if len(tuples) > 1:
            names = []
            for t in tuples:
                names.append(t[1])
            raise ArgumentError(None, "ambiguous option: " +
                                self.arg_strings[start_index] +
                                " could match " + ", ".join(names))
        action, option_string, sep, explicit_arg = tuples[0]
        pending = []
        stop = start_index + 1
        while True:
            if action is None:
                self.extras.append(self.arg_strings[start_index])
                return start_index + 1
            if explicit_arg is not None:
                arg_count = _match_count(_optional_spec(action), "A")
                if arg_count == 0 and option_string[1] not in self.p.prefix_chars and explicit_arg != "":
                    if sep or explicit_arg[0] in self.p.prefix_chars:
                        raise ArgumentError(action, "ignored explicit argument " +
                                            repr(explicit_arg))
                    pending.append((action, [], option_string))
                    option_string = option_string[0] + explicit_arg[0]
                    if option_string in self.p._option_string_actions:
                        action = self.p._option_string_actions[option_string]
                        explicit_arg = explicit_arg[1:]
                        if not explicit_arg:
                            sep = None
                            explicit_arg = None
                        elif explicit_arg[0] == "=":
                            sep = "="
                            explicit_arg = explicit_arg[1:]
                        else:
                            sep = ""
                    else:
                        self.extras.append(option_string[0] + explicit_arg)
                        stop = start_index + 1
                        break
                elif arg_count == 1:
                    stop = start_index + 1
                    pending.append((action, [explicit_arg], option_string))
                    break
                else:
                    raise ArgumentError(action, "ignored explicit argument " +
                                        repr(explicit_arg))
            else:
                start = start_index + 1
                arg_count = _match_count(_optional_spec(action), self.pattern[start:])
                if arg_count < 0:
                    raise ArgumentError(action, _nargs_error(action.nargs))
                stop = start + arg_count
                pending.append((action, self.arg_strings[start:stop], option_string))
                break
        for action, args, option_string in pending:
            self.warn_deprecated(action, option_string)
            self.take_action(action, args, option_string)
        return stop

    def consume_positionals(self, start_index):
        counts = _match_partial(self.positionals, self.pattern[start_index:])
        n = 0
        for arg_count in counts:
            action = self.positionals[n]
            args = self.arg_strings[start_index:start_index + arg_count]
            if action.nargs == PARSER:
                if self.pattern[start_index] == "-":
                    args = args[1:]
            elif action.nargs != REMAINDER:
                seg = self.pattern[start_index:start_index + arg_count]
                if "-" in seg:
                    k = args.index("--")
                    args = args[:k] + args[k + 1:]
            start_index = start_index + arg_count
            if args:
                self.warn_deprecated(action, action.dest)
            self.take_action(action, args)
            n = n + 1
        self.positionals = self.positionals[n:]
        return start_index

    def run(self, intermixed):
        last = -1
        for k in self.option_indices:
            if k > last:
                last = k
        start = 0
        held = []               # intermixed: arguments kept for the end
        while start <= last:
            next_option = start
            while next_option not in self.option_indices:
                next_option = next_option + 1
            if start != next_option:
                if intermixed:
                    for s in self.arg_strings[start:next_option]:
                        held.append(s)
                    start = next_option
                else:
                    end = self.consume_positionals(start)
                    if end > start:
                        start = end
                        continue
                    start = end
            if start not in self.option_indices:
                for s in self.arg_strings[start:next_option]:
                    self.extras.append(s)
                start = next_option
            start = self.consume_optional(start)
        if intermixed:
            held = held + self.arg_strings[start:]
            unknown = list(self.extras)
            while self.extras:
                self.extras.pop()
            self.arg_strings = held
            self.pattern = "".join(["-" if s == "--" else "A" for s in held])
            start = 0
        stop = self.consume_positionals(start)
        for s in self.arg_strings[stop:]:
            self.extras.append(s)
        if intermixed:
            self.extras.extend(unknown)

        required = []
        for a in self.p._actions:
            if a in self.seen:
                continue
            if a.required:
                required.append(str(_get_action_name(a)))
            elif a.default is not None and isinstance(a.default, str) and \
                    _pxxattr.has_attr(self.ns, a.dest) and a.default is _pxxattr.attr(self.ns, a.dest):
                setattr(self.ns, a.dest, self.p._get_value(a, a.default))
        if required:
            raise ArgumentError(None, "the following arguments are required: " +
                                ", ".join(required))
        for group in self.p._mutually_exclusive_groups:
            if not group.required:
                continue
            hit = False
            for a in group._group_actions:
                if a in self.seen_non_default:
                    hit = True
            if not hit:
                names = []
                for a in group._group_actions:
                    if a.help != SUPPRESS:
                        names.append(str(_get_action_name(a)))
                raise ArgumentError(None, "one of the arguments " + " ".join(names) +
                                    " is required")


def _nargs_error(nargs):
    if nargs is None:
        return "expected one argument"
    if nargs == OPTIONAL:
        return "expected at most one argument"
    if nargs == ONE_OR_MORE:
        return "expected at least one argument"
    if nargs == 1:
        return "expected 1 argument"
    return "expected " + str(nargs) + " arguments"


# -- the pattern matcher ---------------------------------------------------
#
# CPython builds one regular expression per nargs and matches the whole
# command-line pattern with re. Every nargs pattern this shim accepts is a
# short sequence of "one character class, repeated between lo and hi times",
# so a spec is a list of (chars, lo, hi) and a backtracking matcher over those
# gives the same greedy-first answer re does.

_MANY = 1000000


def _positional_spec(action: Any):
    n = action.nargs
    if n is None:
        return [("-", 0, _MANY), ("A", 1, 1), ("-", 0, _MANY)]
    if n == OPTIONAL:
        return [("-", 0, _MANY), ("A", 0, 1), ("-", 0, _MANY)]
    if n == ZERO_OR_MORE:
        return [("-", 0, _MANY), ("A-", 0, _MANY)]
    if n == ONE_OR_MORE:
        return [("-", 0, _MANY), ("A", 1, 1), ("A-", 0, _MANY)]
    if n == PARSER:
        return [("-", 0, _MANY), ("A", 1, 1), ("-AO", 0, _MANY)]
    if n == REMAINDER:
        return [("AO-", 0, _MANY)]
    if n == SUPPRESS:
        return [("-", 0, _MANY)]
    out = [("-", 0, _MANY)]
    for i in range(n):
        out.append(("A", 1, 1))
        out.append(("-", 0, _MANY))
    return out


def _optional_spec(action: Any):
    n = action.nargs
    if n is None:
        return [("A", 1, 1)]
    if n == OPTIONAL:
        return [("A", 0, 1)]
    if n == ZERO_OR_MORE:
        return [("A", 0, _MANY)]
    if n == ONE_OR_MORE:
        return [("A", 1, 1), ("A", 0, _MANY)]
    if n == REMAINDER:
        return [("AO", 0, _MANY)]
    if n == PARSER:
        return [("A", 1, 1), ("AO", 0, _MANY)]
    if n == SUPPRESS:
        return []
    return [("A", n, n)]


def _match_count(spec, pattern):
    # length of the greedy match of one optional's spec at the start of
    # pattern, or -1 for no match
    ends = _match_groups([spec], pattern)
    if ends is None:
        return -1
    return ends[0]


def _match_groups(specs, pattern):
    # match the concatenation of specs at the start of pattern; returns the
    # length each spec consumed, or None
    items = []          # (chars, lo, hi, group index)
    g = 0
    for spec in specs:
        for chars, lo, hi in spec:
            items.append((chars, lo, hi, g))
        g = g + 1
    lens = [0] * len(specs)
    if _match_from(items, 0, pattern, 0, lens):
        return lens
    return None


def _match_from(items, k, pattern, pos, lens):
    if k == len(items):
        return True
    chars, lo, hi, g = items[k]
    # how far can this item run?
    n = 0
    while n < hi and pos + n < len(pattern) and pattern[pos + n] in chars:
        n = n + 1
    if n < lo:
        return False
    while n >= lo:
        lens[g] = lens[g] + n
        if _match_from(items, k + 1, pattern, pos + n, lens):
            return True
        lens[g] = lens[g] - n
        n = n - 1
    return False


def _match_partial(actions, pattern):
    # CPython's _match_arguments_partial
    i = len(actions)
    while i > 0:
        specs = []
        for a in actions[:i]:
            specs.append(_positional_spec(a))
        lens = _match_groups(specs, pattern)
        if lens is not None:
            end = 0
            for n in lens:
                end = end + n
            if end < len(pattern) and pattern[end] == "O":
                while lens and not lens[-1]:
                    lens = lens[:-1]
            return lens
        i = i - 1
    return []
