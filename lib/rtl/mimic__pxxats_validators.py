# SPDX-License-Identifier: 0BSD
"""attr.validators (see mimic__pxxats.py)"""
import operator
import re
from contextlib import contextmanager
from typing import Any
from _pxxats import _run, and_, set_run_validators, get_run_validators
from _pxxats_exceptions import NotCallableError


def set_disabled(disabled: Any) -> None:
    set_run_validators(not disabled)


def get_disabled() -> Any:
    return not get_run_validators()


@contextmanager
def disabled() -> Any:
    set_run_validators(False)
    try:
        yield
    finally:
        set_run_validators(True)


class _InstanceOf:
    def __init__(self, type: Any) -> None:
        self.type: Any = type

    def __call__(self, inst: Any, attr: Any, value: Any) -> None:
        if not isinstance(value, self.type):
            raise TypeError("'" + attr.name + "' must be " + repr(self.type) + " (got " + repr(value) + " that is a "
                            + repr(value.__class__) + ").", attr, self.type, value)

    def __repr__(self) -> str:
        return "<instance_of validator for type " + repr(self.type) + ">"

    def __eq__(self, other: Any) -> Any:
        if other.__class__ is not self.__class__:
            return NotImplemented
        return (self.type,) == (other.type,)

    def __hash__(self) -> int:
        return hash((self.type,))


def instance_of(type: Any) -> Any:
    return _InstanceOf(type)


class _MatchesRe:
    def __init__(self, pattern: Any, func: Any) -> None:
        self.pattern: Any = pattern
        self.func: Any = func

    def __call__(self, inst: Any, attr: Any, value: Any) -> None:
        if not self.func(value):
            raise ValueError("'" + attr.name + "' must match regex " + repr(self.pattern.pattern) + " (" + repr(value)
                             + " doesn't)", attr, self.pattern, value)

    def __repr__(self) -> str:
        return "<matches_re validator for pattern " + repr(self.pattern) + ">"

    def __eq__(self, other: Any) -> Any:
        if other.__class__ is not self.__class__:
            return NotImplemented
        return (self.pattern, self.func,) == (other.pattern, other.func,)

    def __hash__(self) -> int:
        return hash((self.pattern, self.func,))


def matches_re(regex: Any, flags: Any = 0, func: Any = None) -> Any:
    if func is not None and func is not re.fullmatch and func is not re.search and func is not re.match:
        raise ValueError("'func' must be one of None, fullmatch, match, search.")
    pattern: Any = regex
    if isinstance(regex, re.Pattern):
        if flags:
            raise TypeError("'flags' can only be used with a string pattern; pass flags to re.compile() instead")
    else:
        pattern = re.compile(regex, flags)
    if func is re.match:
        return _MatchesRe(pattern, pattern.match)
    if func is re.search:
        return _MatchesRe(pattern, pattern.search)
    return _MatchesRe(pattern, pattern.fullmatch)


class _Optional:
    def __init__(self, validator: Any) -> None:
        self.validator: Any = validator

    def __call__(self, inst: Any, attr: Any, value: Any) -> None:
        if value is not None:
            self.validator(inst, attr, value)

    def __repr__(self) -> str:
        return "<optional validator for " + repr(self.validator) + " or None>"

    def __eq__(self, other: Any) -> Any:
        if other.__class__ is not self.__class__:
            return NotImplemented
        return (self.validator,) == (other.validator,)

    def __hash__(self) -> int:
        return hash((self.validator,))


def optional(validator: Any) -> Any:
    if isinstance(validator, (list, tuple)):
        return _Optional(and_(*validator))
    return _Optional(validator)


class _In:
    def __init__(self, options: Any) -> None:
        self.options: Any = options

    def __call__(self, inst: Any, attr: Any, value: Any) -> None:
        found: Any = False
        try:
            found = value in self.options
        except TypeError:
            found = False
        if not found:
            raise ValueError("'" + attr.name + "' must be in " + repr(self.options) + " (got " + repr(value) + ")", attr,
                             self.options, value)

    def __repr__(self) -> str:
        return "<in_ validator with options " + repr(self.options) + ">"

    def __eq__(self, other: Any) -> Any:
        if other.__class__ is not self.__class__:
            return NotImplemented
        return (self.options,) == (other.options,)

    def __hash__(self) -> int:
        return hash((self.options,))


def in_(options: Any) -> Any:
    return _In(options)


class _IsCallable:
    def __call__(self, inst: Any, attr: Any, value: Any) -> None:
        if not callable(value):
            raise NotCallableError("'" + attr.name + "' must be callable (got " + repr(value) + " that is a "
                                   + repr(value.__class__) + ").", value)

    def __repr__(self) -> str:
        return "<is_callable validator>"


def is_callable() -> Any:
    return _IsCallable()


class _DeepIterable:
    def __init__(self, member_validator: Any, iterable_validator: Any) -> None:
        self.member_validator: Any = member_validator
        self.iterable_validator: Any = iterable_validator

    def __call__(self, inst: Any, attr: Any, value: Any) -> None:
        if self.iterable_validator is not None:
            self.iterable_validator(inst, attr, value)
        for member in value:
            self.member_validator(inst, attr, member)

    def __repr__(self) -> str:
        return ("<deep_iterable validator for" + ("" if self.iterable_validator is None else " " + repr(self.iterable_validator))
                + " iterables of " + repr(self.member_validator) + ">")

    def __eq__(self, other: Any) -> Any:
        if other.__class__ is not self.__class__:
            return NotImplemented
        return (self.member_validator, self.iterable_validator,) == (other.member_validator, other.iterable_validator,)

    def __hash__(self) -> int:
        return hash((self.member_validator, self.iterable_validator,))


def deep_iterable(member_validator: Any, iterable_validator: Any = None) -> Any:
    if isinstance(member_validator, (list, tuple)):
        member_validator = and_(*member_validator)
    if isinstance(iterable_validator, (list, tuple)):
        iterable_validator = and_(*iterable_validator)
    return _DeepIterable(member_validator, iterable_validator)


class _DeepMapping:
    def __init__(self, key_validator: Any, value_validator: Any, mapping_validator: Any) -> None:
        self.key_validator: Any = key_validator
        self.value_validator: Any = value_validator
        self.mapping_validator: Any = mapping_validator

    def __call__(self, inst: Any, attr: Any, value: Any) -> None:
        if self.mapping_validator is not None:
            self.mapping_validator(inst, attr, value)
        for key in value:
            if self.key_validator is not None:
                self.key_validator(inst, attr, key)
            if self.value_validator is not None:
                self.value_validator(inst, attr, value[key])

    def __repr__(self) -> str:
        return ("<deep_mapping validator for objects mapping " + repr(self.key_validator) + " to "
                + repr(self.value_validator) + ">")

    def __eq__(self, other: Any) -> Any:
        if other.__class__ is not self.__class__:
            return NotImplemented
        return (self.key_validator, self.value_validator, self.mapping_validator,) == (other.key_validator, other.value_validator, other.mapping_validator,)

    def __hash__(self) -> int:
        return hash((self.key_validator, self.value_validator, self.mapping_validator,))


def deep_mapping(key_validator: Any = None, value_validator: Any = None, mapping_validator: Any = None) -> Any:
    if key_validator is None and value_validator is None:
        raise ValueError("At least one of key_validator or value_validator must be provided")
    if isinstance(key_validator, (list, tuple)):
        key_validator = and_(*key_validator)
    if isinstance(value_validator, (list, tuple)):
        value_validator = and_(*value_validator)
    if isinstance(mapping_validator, (list, tuple)):
        mapping_validator = and_(*mapping_validator)
    return _DeepMapping(key_validator, value_validator, mapping_validator)


class _Number:
    def __init__(self, bound: Any, compare_op: Any, compare_func: Any) -> None:
        self.bound: Any = bound
        self.compare_op: Any = compare_op
        self.compare_func: Any = compare_func

    def __call__(self, inst: Any, attr: Any, value: Any) -> None:
        if not self.compare_func(value, self.bound):
            raise ValueError("'" + attr.name + "' must be " + self.compare_op + " " + str(self.bound) + ": " + str(value))

    def __repr__(self) -> str:
        return "<Validator for x " + self.compare_op + " " + str(self.bound) + ">"

    def __eq__(self, other: Any) -> Any:
        if other.__class__ is not self.__class__:
            return NotImplemented
        return (self.bound, self.compare_op, self.compare_func,) == (other.bound, other.compare_op, other.compare_func,)

    def __hash__(self) -> int:
        return hash((self.bound, self.compare_op, self.compare_func,))


def lt(val: Any) -> Any:
    return _Number(val, "<", operator.lt)


def le(val: Any) -> Any:
    return _Number(val, "<=", operator.le)


def ge(val: Any) -> Any:
    return _Number(val, ">=", operator.ge)


def gt(val: Any) -> Any:
    return _Number(val, ">", operator.gt)


class _MaxLength:
    def __init__(self, max_length: Any) -> None:
        self.max_length: Any = max_length

    def __call__(self, inst: Any, attr: Any, value: Any) -> None:
        if len(value) > self.max_length:
            raise ValueError("Length of '" + attr.name + "' must be <= " + str(self.max_length) + ": " + str(len(value)))

    def __repr__(self) -> str:
        return "<max_len validator for " + str(self.max_length) + ">"

    def __eq__(self, other: Any) -> Any:
        if other.__class__ is not self.__class__:
            return NotImplemented
        return (self.max_length,) == (other.max_length,)

    def __hash__(self) -> int:
        return hash((self.max_length,))


def max_len(length: Any) -> Any:
    return _MaxLength(length)


class _MinLength:
    def __init__(self, min_length: Any) -> None:
        self.min_length: Any = min_length

    def __call__(self, inst: Any, attr: Any, value: Any) -> None:
        if len(value) < self.min_length:
            raise ValueError("Length of '" + attr.name + "' must be >= " + str(self.min_length) + ": " + str(len(value)))

    def __repr__(self) -> str:
        return "<min_len validator for " + str(self.min_length) + ">"

    def __eq__(self, other: Any) -> Any:
        if other.__class__ is not self.__class__:
            return NotImplemented
        return (self.min_length,) == (other.min_length,)

    def __hash__(self) -> int:
        return hash((self.min_length,))


def min_len(length: Any) -> Any:
    return _MinLength(length)


class _SubclassOf:
    def __init__(self, type: Any) -> None:
        self.type: Any = type

    def __call__(self, inst: Any, attr: Any, value: Any) -> None:
        if not issubclass(value, self.type):
            raise TypeError("'" + attr.name + "' must be a subclass of " + repr(self.type) + " (got " + repr(value) + ").",
                            attr, self.type, value)

    def __repr__(self) -> str:
        return "<subclass_of validator for type " + repr(self.type) + ">"

    def __eq__(self, other: Any) -> Any:
        if other.__class__ is not self.__class__:
            return NotImplemented
        return (self.type,) == (other.type,)

    def __hash__(self) -> int:
        return hash((self.type,))


def _subclass_of(type: Any) -> Any:
    return _SubclassOf(type)


class _Not:
    def __init__(self, validator: Any, msg: Any, exc_types: Any) -> None:
        self.validator: Any = validator
        self.msg: Any = msg
        self.exc_types: Any = exc_types

    def __call__(self, inst: Any, attr: Any, value: Any) -> None:
        try:
            self.validator(inst, attr, value)
        except Exception as e:
            if isinstance(e, self.exc_types):
                return
            raise
        raise ValueError(self.msg.format(validator=self.validator, exc_types=self.exc_types), attr, self.validator, value,
                         self.exc_types)

    def __repr__(self) -> str:
        return "<not_ validator wrapping " + repr(self.validator) + ", capturing " + repr(self.exc_types) + ">"

    def __eq__(self, other: Any) -> Any:
        if other.__class__ is not self.__class__:
            return NotImplemented
        return (self.validator, self.msg, self.exc_types,) == (other.validator, other.msg, other.exc_types,)

    def __hash__(self) -> int:
        return hash((self.validator, self.msg, self.exc_types,))


def not_(validator: Any, *, msg: Any = None, exc_types: Any = (ValueError, TypeError)) -> Any:
    if msg is None:
        msg = "not_ validator child '{validator!r}' did not raise a captured error"
    if not isinstance(exc_types, tuple):
        exc_types = (exc_types,)
    return _Not(validator, msg, exc_types)


class _Or:
    def __init__(self, validators: Any) -> None:
        self.validators: Any = validators

    def __call__(self, inst: Any, attr: Any, value: Any) -> None:
        for v in self.validators:
            try:
                v(inst, attr, value)
            except Exception:
                continue
            return
        raise ValueError("None of " + repr(self.validators) + " satisfied for value " + repr(value))

    def __repr__(self) -> str:
        return "<or validator wrapping " + repr(self.validators) + ">"

    def __eq__(self, other: Any) -> Any:
        if other.__class__ is not self.__class__:
            return NotImplemented
        return (self.validators,) == (other.validators,)

    def __hash__(self) -> int:
        return hash((self.validators,))


def or_(*validators: Any) -> Any:
    vals: Any = []
    for v in validators:
        vals.extend(v.validators if isinstance(v, _Or) else [v])
    return _Or(tuple(vals))
