# SPDX-License-Identifier: 0BSD
"""mimic__pxxexec -- exec(), eval() and compile().

The source is parsed once into a tree of nodes (kept per source text) and the
nodes run themselves: `ev` answers an expression's value, `ex` runs a statement
and answers how it ended, `exg` is `ex` for a body that yields. Everything a
program can see -- operators, calls, exceptions, iteration -- is this runtime's
own, so exec'd code behaves as compiled code does.

A class made by exec'd code is a `XClass`, its instances `XObj` (`XError` when it
derives from an exception). Knowingly absent: match statements, async, `import`
of a module the namespace does not hold, a yield inside a larger expression, and
a class derived from a compiled class that is not an exception.
"""

from typing import Any

import sys
import _pxxattr
import _pxxown

NORMAL = 0
BREAK = 1
CONTINUE = 2
RETURN = 3

KEYWORDS = {"False", "None", "True", "and", "as", "assert", "async", "await", "break", "class",
            "continue", "def", "del", "elif", "else", "except", "finally", "for", "from",
            "global", "if", "import", "in", "is", "lambda", "nonlocal", "not", "or", "pass",
            "raise", "return", "try", "while", "with", "yield"}


BUILTINS: dict = {}     # filled in below, once its functions exist


class XFrame:
    def __init__(self, g: dict, l: dict, up: Any):
        self.g: dict = g        # globals
        self.l: dict = l        # this scope's names
        self.up: Any = up       # the frame of the def around this one
        self.lm: Any = None     # the caller's own mapping, asked instead of l...
        self.gm: Any = None     # ...and of g
        self.ret: Any = None    # what `return` answered, or a yield was sent
        self.fn: Any = None     # the function that runs, for super()
        self.exc: Any = None    # the exception being handled, for a bare raise


# -- names -----------------------------------------------------------------


class XScope:
    """The names a def, a class body, a comprehension or the whole source binds."""

    def __init__(self, kind: str, up: Any):
        self.kind: str = kind       # "module", "def", "class"
        self.up: Any = up
        self.bound = {}
        self.globals = {}
        self.nonlocals = {}
        self.yields = False
        self.name = ""

    def bind(self, name: str):
        self.bound[name] = 1


def _hops(scope: Any, name: str) -> int:
    # how far out the def is that binds name; -1: none, a global
    n = 0
    s: Any = scope.up
    if scope.kind == "def":
        n = 1
    while s is not None:
        if s.kind == "def":
            if name in s.globals:
                return -1
            if name in s.bound:
                return n
            n = n + 1
        s = s.up
    return -1


def _builtin(fr: XFrame, name: str) -> Any:
    b: Any = fr.g.get("__builtins__", None)
    if type(b) is dict:
        if name in b:
            return b[name]
    elif b is None and "__builtins__" in fr.g:
        raise TypeError("'NoneType' object is not subscriptable")
    elif name in BUILTINS:
        return BUILTINS[name]
    e = NameError("name '" + name + "' is not defined")
    e.name = name
    raise e


def _global(fr: XFrame, name: str) -> Any:
    if fr.gm is not None:
        m: Any = fr.gm
        try:
            return m[name]
        except KeyError:
            return _builtin(fr, name)
    g: dict = fr.g
    if name in g:
        return g[name]
    return _builtin(fr, name)


# -- nodes: expressions ----------------------------------------------------


class XNode:
    def ev(self, fr: XFrame) -> Any:
        return None

    def ex(self, fr: XFrame) -> int:
        self.ev(fr)
        return NORMAL

    def exg(self, fr: XFrame) -> Any:
        fr.ret = self.ex(fr)
        return
        yield None

    def store(self, fr: XFrame, v: Any):
        pass

    def delete(self, fr: XFrame):
        pass

    def bump(self, fr: XFrame, op: str, rhs: Any):
        # `target op= rhs`
        self.store(fr, _inplace(op, self.ev(fr), rhs.ev(fr)))


class XConst(XNode):
    def __init__(self, v: Any):
        self.v: Any = v

    def ev(self, fr: XFrame) -> Any:
        return self.v


class XName(XNode):
    def __init__(self, name: str, scope: Any):
        self.name: str = name
        self.scope: Any = scope
        self.kind: int = 0      # 0 local of a def, 1 of a def further out, 2 global, 3 module or class
        self.hops: int = 0

    def settle(self):
        s: Any = self.scope
        name = self.name
        if name in s.globals:
            self.kind = 2
        elif name in s.nonlocals:
            self.kind = 1
            self.hops = _hops(s, name)
            if self.hops < 0:
                raise _syntax("no binding for nonlocal '" + name + "' found", 0)
        elif s.kind == "def":
            if name in s.bound:
                self.kind = 0
            else:
                self.hops = _hops(s, name)
                self.kind = 1 if self.hops >= 0 else 2
        else:
            self.hops = _hops(s, name)
            if s.kind == "class" and name not in s.bound and self.hops >= 0:
                self.kind = 1
            else:
                self.kind = 3

    def _far(self, fr: XFrame) -> XFrame:
        f: XFrame = fr
        n = self.hops
        while n > 0:
            f = f.up
            n = n - 1
        return f

    def ev(self, fr: XFrame) -> Any:
        name = self.name
        k = self.kind
        if k == 0:
            l: dict = fr.l
            if name in l:
                return l[name]
            raise UnboundLocalError("cannot access local variable '" + name +
                                    "' where it is not associated with a value")
        if k == 1:
            f: XFrame = self._far(fr)
            if name in f.l:
                return f.l[name]
            raise NameError("cannot access free variable '" + name +
                            "' where it is not associated with a value in enclosing scope")
        if k == 3:
            if fr.lm is not None:
                own: Any = fr.lm
                try:
                    return own[name]
                except KeyError:
                    return _global(fr, name)
            m: dict = fr.l
            if name in m:
                return m[name]
        return _global(fr, name)

    def store(self, fr: XFrame, v: Any):
        if self.kind == 1:
            f: XFrame = self._far(fr)
            f.l[self.name] = v
        elif self.kind == 2:
            fr.g[self.name] = v
        elif fr.lm is not None:
            own: Any = fr.lm
            own[self.name] = v
        else:
            fr.l[self.name] = v

    def delete(self, fr: XFrame):
        d: dict = fr.l
        if fr.lm is not None and self.kind != 1 and self.kind != 2:
            own: Any = fr.lm
            try:
                del own[self.name]
            except KeyError:
                raise NameError("name '" + self.name + "' is not defined")
            return
        if self.kind == 1:
            f: XFrame = self._far(fr)
            d = f.l
        elif self.kind == 2:
            d = fr.g
        if self.name not in d:
            if self.kind == 0:
                self.ev(fr)
            raise NameError("name '" + self.name + "' is not defined")
        del d[self.name]


class XBin(XNode):
    def __init__(self, a: XNode, b: XNode):
        self.a: XNode = a
        self.b: XNode = b


class XAdd(XBin):
    def ev(self, fr: XFrame) -> Any:
        x: Any = self.a.ev(fr)
        y: Any = self.b.ev(fr)
        return x + y


class XSub(XBin):
    def ev(self, fr: XFrame) -> Any:
        x: Any = self.a.ev(fr)
        y: Any = self.b.ev(fr)
        return x - y


class XMul(XBin):
    def ev(self, fr: XFrame) -> Any:
        x: Any = self.a.ev(fr)
        y: Any = self.b.ev(fr)
        return x * y


class XAnd(XBin):
    def ev(self, fr: XFrame) -> Any:
        x: Any = self.a.ev(fr)
        y: Any = self.b.ev(fr)
        return x & y


class XMod(XBin):
    def ev(self, fr: XFrame) -> Any:
        x: Any = self.a.ev(fr)
        y: Any = self.b.ev(fr)
        if type(y) is int and y != 0:
            return x % y
        return _binary("%", x, y)


class XFloor(XBin):
    def ev(self, fr: XFrame) -> Any:
        x: Any = self.a.ev(fr)
        y: Any = self.b.ev(fr)
        if type(y) is int and y != 0:
            return x // y
        return _binary("//", x, y)


class XDiv(XBin):
    def ev(self, fr: XFrame) -> Any:
        x: Any = self.a.ev(fr)
        y: Any = self.b.ev(fr)
        return x / y


class XOp(XNode):
    """The operators that are less common."""

    def __init__(self, op: str, a: XNode, b: XNode):
        self.op: str = op
        self.a: XNode = a
        self.b: XNode = b

    def ev(self, fr: XFrame) -> Any:
        x: Any = self.a.ev(fr)
        y: Any = self.b.ev(fr)
        return _binary(self.op, x, y)


def _binary(op: str, x: Any, y: Any) -> Any:
    if op == "+":
        return x + y
    if op == "-":
        return x - y
    if op == "*":
        return x * y
    if op == "/":
        return x / y
    if op == "//":
        if _zero(y) and _number(x):
            raise ZeroDivisionError(_zero_text(x, y, "//"))
        return x // y
    if op == "%":
        if _zero(y) and _number(x):
            raise ZeroDivisionError(_zero_text(x, y, "%"))
        return x % y
    if op == "**":
        return x ** y
    if op == "&":
        return x & y
    if op == "|":
        return x | y
    if op == "^":
        return x ^ y
    if op == "<<":
        return x << y
    if op == ">>":
        return x >> y
    return x @ y


def _zero(y: Any) -> bool:
    # compiled code stops the program on these; exec'd code can catch them
    t = type(y)
    return (t is int or t is float or t is bool) and y == 0


def _number(x: Any) -> bool:
    t = type(x)
    return t is int or t is float or t is bool


def _zero_text(x: Any, y: Any, op: str) -> str:
    return "division by zero"


def _inplace(op: str, x: Any, y: Any) -> Any:
    if op == "+":
        x += y
        return x
    if op == "-":
        x -= y
        return x
    if op == "*":
        x *= y
        return x
    if op == "|":
        x |= y
        return x
    if op == "&":
        x &= y
        return x
    if op == "^":
        x ^= y
        return x
    return _binary(op, x, y)


class XNeg(XNode):
    def __init__(self, op: str, a: XNode):
        self.op: str = op
        self.a: XNode = a

    def ev(self, fr: XFrame) -> Any:
        x: Any = self.a.ev(fr)
        if self.op == "-":
            return -x
        if self.op == "+":
            return +x
        return ~x


class XNot(XNode):
    def __init__(self, a: XNode):
        self.a: XNode = a

    def ev(self, fr: XFrame) -> Any:
        x: Any = self.a.ev(fr)
        return not x


class XBool(XNode):
    def __init__(self, is_or: bool, items: list):
        self.is_or: bool = is_or
        self.items: list = items

    def ev(self, fr: XFrame) -> Any:
        x: Any = None
        for it in self.items:
            node: XNode = it
            x = node.ev(fr)
            if x:
                if self.is_or:
                    return x
            elif not self.is_or:
                return x
        return x


class XCompare(XNode):
    def __init__(self, first: XNode, ops: list, items: list):
        self.first: XNode = first
        self.ops: list = ops
        self.items: list = items

    def ev(self, fr: XFrame) -> Any:
        x: Any = self.first.ev(fr)
        r: Any = True
        last = len(self.ops) - 1
        for i in range(last + 1):
            node: XNode = self.items[i]
            y: Any = node.ev(fr)
            r = _compare(self.ops[i], x, y)
            if i < last and not r:
                return r
            x = y
        return r


def _compare(op: str, x: Any, y: Any) -> Any:
    if op == "==":
        return x == y
    if op == "!=":
        return x != y
    if op == "<":
        return x < y
    if op == ">":
        return x > y
    if op == "<=":
        return x <= y
    if op == ">=":
        return x >= y
    if op == "in":
        return x in y
    if op == "not in":
        return x not in y
    if op == "is":
        return x is y
    return x is not y


class XIfElse(XNode):
    def __init__(self, cond: XNode, a: XNode, b: XNode):
        self.cond: XNode = cond
        self.a: XNode = a
        self.b: XNode = b

    def ev(self, fr: XFrame) -> Any:
        c: Any = self.cond.ev(fr)
        if c:
            return self.a.ev(fr)
        return self.b.ev(fr)


class XWalrus(XNode):
    def __init__(self, target: XNode, a: XNode):
        self.target: XNode = target
        self.a: XNode = a

    def ev(self, fr: XFrame) -> Any:
        v: Any = self.a.ev(fr)
        self.target.store(fr, v)
        return v


class XStar(XNode):
    def __init__(self, a: XNode, double: bool):
        self.a: XNode = a
        self.double: bool = double

    def ev(self, fr: XFrame) -> Any:
        return self.a.ev(fr)

    def store(self, fr: XFrame, v: Any):
        self.a.store(fr, v)


def _gather(items: list, fr: XFrame) -> list:
    out: list = []
    for it in items:
        node: XNode = it
        if isinstance(it, XStar):
            for v in _iterate(node.ev(fr)):
                out.append(v)
        else:
            out.append(node.ev(fr))
    return out


class XSeq(XNode):
    """A tuple, list or set display; the first two are targets too."""

    def __init__(self, kind: str, items: list):
        self.kind: str = kind
        self.items: list = items
        self.star: int = -1
        for i in range(len(items)):
            if isinstance(items[i], XStar):
                self.star = i

    def ev(self, fr: XFrame) -> Any:
        out = _gather(self.items, fr)
        if self.kind == "(":
            return tuple(out)
        if self.kind == "{":
            return set(out)
        return out

    def store(self, fr: XFrame, v: Any):
        if self.star < 0 and type(v) is tuple:
            t: tuple = v
            if len(t) == len(self.items):
                i = 0
                for target in self.items:
                    one: XNode = target
                    one.store(fr, t[i])
                    i = i + 1
                return
        vals: list = []
        try:
            for x in _iterate(v):
                vals.append(x)
        except TypeError:
            if hasattr(v, "__iter__"):
                raise
            raise TypeError("cannot unpack non-iterable " + _type_name(v) + " object")
        n = len(self.items)
        if self.star < 0:
            if len(vals) > n:
                raise ValueError("too many values to unpack (expected " + str(n) +
                                 ", got " + str(len(vals)) + ")")
            if len(vals) < n:
                raise ValueError("not enough values to unpack (expected " + str(n) +
                                 ", got " + str(len(vals)) + ")")
        elif len(vals) < n - 1:
            raise ValueError("not enough values to unpack (expected at least " + str(n - 1) +
                             ", got " + str(len(vals)) + ")")
        extra = len(vals) - n + 1
        at = 0
        for i in range(n):
            node: XNode = self.items[i]
            if i == self.star:
                node.store(fr, vals[at:at + extra])
                at = at + extra
            else:
                node.store(fr, vals[at])
                at = at + 1

    def delete(self, fr: XFrame):
        for it in self.items:
            node: XNode = it
            node.delete(fr)


class XDict(XNode):
    def __init__(self, keys: list, vals: list):
        self.keys: list = keys      # None before a `**mapping`
        self.vals: list = vals

    def ev(self, fr: XFrame) -> Any:
        d: Any = {}
        for i in range(len(self.keys)):
            v: XNode = self.vals[i]
            if self.keys[i] is None:
                d.update(v.ev(fr))
            else:
                k: XNode = self.keys[i]
                key: Any = k.ev(fr)
                d[key] = v.ev(fr)
        return d


def _get(o: Any, name: str) -> Any:
    # o.name; an exec'd object answers for its own class, not for its carrier
    if isinstance(o, XObj):
        return o.look(name)
    if isinstance(o, XClass):
        return o.look(name)
    if isinstance(o, XError):
        return o.look(name)
    if isinstance(o, XSuperObj):
        return o.look(name)
    if name == "__cause__" and isinstance(o, BaseException):
        return o.__cause__      # named here, so that `raise` keeps them
    if name == "__context__" and isinstance(o, BaseException):
        return o.__context__
    return _pxxattr.attr(o, name)


class XAttr(XNode):
    def __init__(self, a: XNode, name: str):
        self.a: XNode = a
        self.name: str = name

    def ev(self, fr: XFrame) -> Any:
        o: Any = self.a.ev(fr)
        return _get(o, self.name)

    def store(self, fr: XFrame, v: Any):
        o: Any = self.a.ev(fr)
        _pxxattr.set_attr(o, self.name, v)

    def delete(self, fr: XFrame):
        o: Any = self.a.ev(fr)
        _pxxattr.del_attr(o, self.name)

    def bump(self, fr: XFrame, op: str, rhs: Any):
        o: Any = self.a.ev(fr)
        x: Any = _get(o, self.name)
        _pxxattr.set_attr(o, self.name, _inplace(op, x, rhs.ev(fr)))


class XSlice(XNode):
    def __init__(self, a: Any, b: Any, c: Any):
        self.a: Any = a
        self.b: Any = b
        self.c: Any = c

    def ev(self, fr: XFrame) -> Any:
        lo: Any = None
        hi: Any = None
        step: Any = None
        if self.a is not None:
            lo = self.a.ev(fr)
        if self.b is not None:
            hi = self.b.ev(fr)
        if self.c is not None:
            step = self.c.ev(fr)
        return slice(lo, hi, step)


class XItem(XNode):
    def __init__(self, a: XNode, i: XNode):
        self.a: XNode = a
        self.i: XNode = i

    def ev(self, fr: XFrame) -> Any:
        o: Any = self.a.ev(fr)
        i: Any = self.i.ev(fr)
        return o[i]

    def store(self, fr: XFrame, v: Any):
        o: Any = self.a.ev(fr)
        i: Any = self.i.ev(fr)
        o[i] = v

    def delete(self, fr: XFrame):
        o: Any = self.a.ev(fr)
        i: Any = self.i.ev(fr)
        del o[i]

    def bump(self, fr: XFrame, op: str, rhs: Any):
        o: Any = self.a.ev(fr)
        i: Any = self.i.ev(fr)
        x: Any = o[i]
        o[i] = _inplace(op, x, rhs.ev(fr))


class XCall(XNode):
    def __init__(self, fn: XNode, args: list, names: list, vals: list):
        self.fn: XNode = fn
        self.args: list = args
        self.names: list = names    # keywords; None before a `**mapping`
        self.vals: list = vals
        self.n: int = len(args)
        if names:
            self.n = -1
        for a in args:
            if isinstance(a, XStar):
                self.n = -1

    def ev(self, fr: XFrame) -> Any:
        n = self.n
        f: Any = self.fn.ev(fr)
        if n == 0:
            return f()
        if n == 1:
            a0: XNode = self.args[0]
            v0: Any = a0.ev(fr)
            return f(v0)
        if n == 2:
            b0: XNode = self.args[0]
            b1: XNode = self.args[1]
            w0: Any = b0.ev(fr)
            w1: Any = b1.ev(fr)
            return f(w0, w1)
        args = _gather(self.args, fr)
        if not self.names:
            return f(*args)
        kw: dict = {}
        for i in range(len(self.names)):
            node: XNode = self.vals[i]
            v: Any = node.ev(fr)
            if self.names[i] is None:
                for k in v:
                    if type(k) is not str:
                        raise TypeError("keywords must be strings")
                    if k in kw:
                        raise TypeError(_callee(f) + "got multiple values for keyword argument '" +
                                        k + "'")
                    kw[k] = v[k]
            else:
                kw[self.names[i]] = v
        return f(*args, **kw)


def _callee(f: Any) -> str:
    if isinstance(f, function):
        return f.__qualname__ + "() "
    return ""


class XSuper(XNode):
    """super() without arguments"""

    def ev(self, fr: XFrame) -> Any:
        f: Any = fr
        while f is not None and (f.fn is None or f.fn.owner is None):
            f = f.up
        if f is None:
            raise RuntimeError("super(): no arguments")
        return XSuperObj(f.fn.owner, f.l[f.fn.names[0]])


class XFormat(XNode):
    """An f-string: text and (value, conversion, spec) fields."""

    def __init__(self, parts: list):
        self.parts: list = parts

    def ev(self, fr: XFrame) -> Any:
        out: list = []
        for p in self.parts:
            node: XNode = p
            out.append(str(node.ev(fr)))
        return "".join(out)


class XField(XNode):
    def __init__(self, a: XNode, conv: str, spec: Any):
        self.a: XNode = a
        self.conv: str = conv
        self.spec: Any = spec

    def ev(self, fr: XFrame) -> Any:
        v: Any = self.a.ev(fr)
        if self.conv == "r":
            v = repr(v)
        elif self.conv == "s":
            v = str(v)
        elif self.conv == "a":
            v = ascii(v)
        spec = ""
        if self.spec is not None:
            spec = str(self.spec.ev(fr))
        if isinstance(v, XObj):
            return v.__format__(spec)
        return format(v, spec)


class XLambda(XNode):
    def __init__(self, code: Any):
        self.code: Any = code

    def ev(self, fr: XFrame) -> Any:
        return _make_function(self.code, fr)


class XComp(XNode):
    """A comprehension or generator expression, in a scope of its own."""

    def __init__(self, kind: str, key: Any, elt: XNode, loops: list):
        self.kind: str = kind
        self.key: Any = key
        self.elt: XNode = elt
        self.loops: list = loops    # (target, iterable, conditions)

    def ev(self, fr: XFrame) -> Any:
        first: XNode = self.loops[0][1]
        source: Any = first.ev(fr)
        up: Any = fr
        inner = XFrame(fr.g, {}, up)
        inner.gm = fr.gm
        if fr.fn is not None:
            inner.fn = fr.fn
        if self.kind == "(":
            return self.lazy(inner, source, 0)
        if self.kind == ":":
            d: Any = {}
            self.fill(inner, source, 0, d)
            return d
        out: list = []
        self.fill(inner, source, 0, out)
        if self.kind == "{":
            return set(out)
        return out

    def fill(self, fr: XFrame, source: Any, at: int, out: Any):
        target: XNode = self.loops[at][0]
        conds: list = self.loops[at][2]
        last = at + 1 == len(self.loops)
        for v in _iterate(source):
            target.store(fr, v)
            if conds and not _all_true(conds, fr):
                continue
            if not last:
                nxt: XNode = self.loops[at + 1][1]
                self.fill(fr, nxt.ev(fr), at + 1, out)
            elif self.key is not None:
                k: Any = self.key.ev(fr)
                out[k] = self.elt.ev(fr)
            else:
                out.append(self.elt.ev(fr))

    def lazy(self, fr: XFrame, source: Any, at: int) -> Any:
        target: XNode = self.loops[at][0]
        conds: list = self.loops[at][2]
        last = at + 1 == len(self.loops)
        for v in _iterate(source):
            target.store(fr, v)
            if conds and not _all_true(conds, fr):
                continue
            if last:
                yield self.elt.ev(fr)
            else:
                nxt: XNode = self.loops[at + 1][1]
                yield from self.lazy(fr, nxt.ev(fr), at + 1)


def _all_true(conds: list, fr: XFrame) -> bool:
    for c in conds:
        node: XNode = c
        v: Any = node.ev(fr)
        if not v:
            return False
    return True


# -- nodes: statements -----------------------------------------------------


class XShow(XNode):
    """An expression statement typed at a prompt."""

    def __init__(self, value: Any):
        self.value: Any = value

    def ex(self, fr: XFrame) -> int:
        node: XNode = self.value
        v: Any = node.ev(fr)
        if v is not None:
            print(repr(v))
            BUILTINS["_"] = v
        return NORMAL


class XBlock(XNode):
    def __init__(self, items: list):
        self.items: list = items

    def ex(self, fr: XFrame) -> int:
        for it in self.items:
            node: XNode = it
            how = node.ex(fr)
            if how != NORMAL:
                return how
        return NORMAL

    def exg(self, fr: XFrame) -> Any:
        for it in self.items:
            node: XNode = it
            how = NORMAL
            if isinstance(it, XYielding):
                how = yield from it.exg(fr)
            else:
                how = node.ex(fr)
            if how != NORMAL:
                return how
        return NORMAL


class XYielding(XNode):
    """A statement with a yield in it: `exg` runs it, answering how it ended."""


class XAssign(XNode):
    def __init__(self, targets: list, a: XNode):
        self.targets: list = targets
        self.a: XNode = a

    def ex(self, fr: XFrame) -> int:
        v: Any = self.a.ev(fr)
        for t in self.targets:
            node: XNode = t
            node.store(fr, v)
        return NORMAL


class XBump(XNode):
    def __init__(self, op: str, target: XNode, a: XNode):
        self.op: str = op
        self.target: XNode = target
        self.a: XNode = a

    def ex(self, fr: XFrame) -> int:
        self.target.bump(fr, self.op, self.a)
        return NORMAL


class XAnnotated(XNode):
    def __init__(self, target: Any, note: XNode, a: Any, scope: Any):
        self.target: Any = target
        self.note: XNode = note
        self.a: Any = a
        self.scope: Any = scope

    def ex(self, fr: XFrame) -> int:
        if self.a is not None:
            self.target.store(fr, self.a.ev(fr))
        return NORMAL


class XDel(XNode):
    def __init__(self, targets: list):
        self.targets: list = targets

    def ex(self, fr: XFrame) -> int:
        for t in self.targets:
            node: XNode = t
            node.delete(fr)
        return NORMAL


class XLeave(XNode):
    """pass, break, continue"""

    def __init__(self, how: int):
        self.how: int = how

    def ex(self, fr: XFrame) -> int:
        return self.how


class XReturn(XNode):
    def __init__(self, a: Any):
        self.a: Any = a

    def ex(self, fr: XFrame) -> int:
        v: Any = None
        if self.a is not None:
            v = self.a.ev(fr)
        fr.ret = v
        return RETURN


class XYield(XYielding):
    """`yield x`, `y = yield x`, `yield from x`, `return (yield x)`"""

    def __init__(self, a: Any, whole: bool, targets: list, back: bool):
        self.a: Any = a
        self.whole: bool = whole
        self.targets: list = targets
        self.back: bool = back

    def exg(self, fr: XFrame) -> Any:
        v: Any = None
        if self.a is not None:
            v = self.a.ev(fr)
        got: Any = None
        if self.whole:
            got = yield from _iterate(v)
        else:
            got = yield v
        for t in self.targets:
            node: XNode = t
            node.store(fr, got)
        if self.back:
            fr.ret = got
            return RETURN
        return NORMAL


class XIf(XNode):
    def __init__(self, cond: XNode, a: XNode, b: Any):
        self.cond: XNode = cond
        self.a: XNode = a
        self.b: Any = b

    def ex(self, fr: XFrame) -> int:
        c: Any = self.cond.ev(fr)
        if c:
            return self.a.ex(fr)
        if self.b is not None:
            node: XNode = self.b
            return node.ex(fr)
        return NORMAL


class XIfG(XYielding):
    def __init__(self, cond: XNode, a: Any, b: Any):
        self.cond: XNode = cond
        self.a: Any = a
        self.b: Any = b

    def exg(self, fr: XFrame) -> Any:
        c: Any = self.cond.ev(fr)
        how = NORMAL
        if c:
            how = yield from self.a.exg(fr)
        elif self.b is not None:
            how = yield from self.b.exg(fr)
        return how


class XWhile(XNode):
    def __init__(self, cond: XNode, a: XNode, b: Any):
        self.cond: XNode = cond
        self.a: XNode = a
        self.b: Any = b

    def ex(self, fr: XFrame) -> int:
        while True:
            c: Any = self.cond.ev(fr)
            if not c:
                break
            how = self.a.ex(fr)
            if how == BREAK:
                return NORMAL
            if how == RETURN:
                return how
        if self.b is not None:
            node: XNode = self.b
            return node.ex(fr)
        return NORMAL


class XWhileG(XYielding):
    def __init__(self, cond: XNode, a: Any, b: Any):
        self.cond: XNode = cond
        self.a: Any = a
        self.b: Any = b

    def exg(self, fr: XFrame) -> Any:
        how = NORMAL
        while True:
            c: Any = self.cond.ev(fr)
            if not c:
                break
            how = yield from self.a.exg(fr)
            if how == BREAK:
                return NORMAL
            if how == RETURN:
                return how
        how = NORMAL
        if self.b is not None:
            how = yield from self.b.exg(fr)
        return how


class XFor(XNode):
    def __init__(self, target: XNode, it: XNode, a: XNode, b: Any):
        self.target: XNode = target
        self.it: XNode = it
        self.a: XNode = a
        self.b: Any = b

    def ex(self, fr: XFrame) -> int:
        for v in _iterate(self.it.ev(fr)):
            self.target.store(fr, v)
            how = self.a.ex(fr)
            if how == BREAK:
                return NORMAL
            if how == RETURN:
                return how
        if self.b is not None:
            node: XNode = self.b
            return node.ex(fr)
        return NORMAL


class XForG(XYielding):
    def __init__(self, target: XNode, it: XNode, a: Any, b: Any):
        self.target: XNode = target
        self.it: XNode = it
        self.a: Any = a
        self.b: Any = b

    def exg(self, fr: XFrame) -> Any:
        how = NORMAL
        for v in _iterate(self.it.ev(fr)):
            self.target.store(fr, v)
            how = yield from self.a.exg(fr)
            if how == BREAK:
                return NORMAL
            if how == RETURN:
                return how
        how = NORMAL
        if self.b is not None:
            how = yield from self.b.exg(fr)
        return how


class XRaise(XNode):
    def __init__(self, a: Any, cause: Any):
        self.a: Any = a
        self.cause: Any = cause

    def ex(self, fr: XFrame) -> int:
        if self.a is None:
            f: Any = fr
            while f is not None:
                if f.exc is not None:
                    raise f.exc
                f = f.up
            raise RuntimeError("No active exception to reraise")
        e: Any = self.a.ev(fr)
        if isinstance(e, XClass) or isinstance(e, type):
            e = e()
        if not isinstance(e, BaseException):
            raise TypeError("exceptions must derive from BaseException")
        if self.cause is not None:
            c: Any = self.cause.ev(fr)
            if isinstance(c, XClass) or isinstance(c, type):
                c = c()
            raise e from c
        raise e


def _matches(e: Any, what: Any) -> bool:
    if type(what) is tuple:
        for w in what:
            if _matches(e, w):
                return True
        return False
    if isinstance(what, XClass):
        return isinstance(e, XError) and what in e.xclass.mro
    if not isinstance(what, type):
        raise TypeError("catching classes that do not inherit from BaseException is not allowed")
    if isinstance(e, XError):
        return _native_kin(e.xclass, what)
    return isinstance(e, what)


class XTry(XNode):
    def __init__(self, body: XNode, arms: list, other: Any, final: Any):
        self.body: XNode = body
        self.arms: list = arms      # (type or None, target or None, block)
        self.other: Any = other
        self.final: Any = final

    def ex(self, fr: XFrame) -> int:
        if self.final is None:
            return self.guarded(fr)
        how = NORMAL
        last: XNode = self.final
        try:
            how = self.guarded(fr)
        except BaseException:
            end = last.ex(fr)
            if end != NORMAL:
                return end
            raise
        kept: Any = fr.ret
        end2 = last.ex(fr)
        if end2 != NORMAL:
            return end2
        fr.ret = kept
        return how

    def guarded(self, fr: XFrame) -> int:
        how = NORMAL
        if not self.arms:
            how = self.body.ex(fr)
        else:
            arm: Any = None
            try:
                how = self.body.ex(fr)
            except BaseException as e:
                arm = self.pick(fr, e)
                if arm is None:
                    raise
                return self.handle(fr, arm, e)
        if how == NORMAL and self.other is not None:
            node: XNode = self.other
            return node.ex(fr)
        return how

    def pick(self, fr: XFrame, e: Any) -> Any:
        for arm in self.arms:
            if arm[0] is None or _matches(e, arm[0].ev(fr)):
                return arm
        return None

    def handle(self, fr: XFrame, arm: Any, e: Any) -> int:
        before: Any = fr.exc
        fr.exc = e
        if arm[1] is not None:
            arm[1].store(fr, e)
        block: XNode = arm[2]
        how = NORMAL
        try:
            how = block.ex(fr)
        finally:
            fr.exc = before
            if arm[1] is not None:
                _forget(arm[1], fr)
        return how


def _forget(target: Any, fr: XFrame):
    try:
        target.delete(fr)
    except NameError:
        pass


class XTryG(XYielding):
    def __init__(self, body: Any, arms: list, other: Any, final: Any):
        self.body: Any = body
        self.arms: list = arms
        self.other: Any = other
        self.final: Any = final
        self.plain: Any = XTry(XBlock([]), arms, None, None)

    def exg(self, fr: XFrame) -> Any:
        how = NORMAL
        failed: Any = None
        try:
            how = yield from self.guarded(fr)
        except BaseException as e:
            if self.final is None:
                raise
            failed = e
        if self.final is not None:
            kept: Any = fr.ret
            end = yield from self.final.exg(fr)
            if end != NORMAL:
                return end
            fr.ret = kept
        if failed is not None:
            raise failed
        return how

    def guarded(self, fr: XFrame) -> Any:
        how = NORMAL
        arm: Any = None
        err: Any = None
        try:
            how = yield from self.body.exg(fr)
        except BaseException as e:
            arm = self.plain.pick(fr, e)
            if arm is None:
                raise
            err = e
        if arm is not None:
            before: Any = fr.exc
            fr.exc = err
            if arm[1] is not None:
                arm[1].store(fr, err)
            how = yield from arm[2].exg(fr)
            fr.exc = before
            if arm[1] is not None:
                _forget(arm[1], fr)
            return how
        if how == NORMAL and self.other is not None:
            how = yield from self.other.exg(fr)
        return how


def _leave(m: Any, e: Any) -> bool:
    r: Any = None
    if e is None:
        r = m.__exit__(None, None, None)
    else:
        r = m.__exit__(_type(e), e, None)
    if r:
        return True
    return False


class XWith(XNode):
    def __init__(self, a: XNode, target: Any, body: XNode):
        self.a: XNode = a
        self.target: Any = target
        self.body: XNode = body

    def ex(self, fr: XFrame) -> int:
        m: Any = self.a.ev(fr)
        v: Any = m.__enter__()
        how = NORMAL
        try:
            if self.target is not None:
                self.target.store(fr, v)
            how = self.body.ex(fr)
        except BaseException as e:
            if _leave(m, e):
                return NORMAL
            raise
        _leave(m, None)
        return how


class XWithG(XYielding):
    def __init__(self, a: XNode, target: Any, body: Any):
        self.a: XNode = a
        self.target: Any = target
        self.body: Any = body

    def exg(self, fr: XFrame) -> Any:
        m: Any = self.a.ev(fr)
        v: Any = m.__enter__()
        how = NORMAL
        try:
            if self.target is not None:
                self.target.store(fr, v)
            how = yield from self.body.exg(fr)
        except BaseException as e:
            if _leave(m, e):
                return NORMAL
            raise
        _leave(m, None)
        return how


class XAssert(XNode):
    def __init__(self, a: XNode, b: Any):
        self.a: XNode = a
        self.b: Any = b

    def ex(self, fr: XFrame) -> int:
        ok: Any = self.a.ev(fr)
        if not ok:
            if self.b is None:
                raise AssertionError()
            raise AssertionError(self.b.ev(fr))
        return NORMAL


class XModule:
    """A standard module the namespace does not hold. A compiled program carries
    the modules it imports, not all of them, so importing one in exec'd code
    works and using it says what to do."""

    def __init__(self, name: str):
        self.__name__ = name

    def look(self, name: str) -> Any:
        raise ImportError("import of " + self.__name__ + " inside exec() is not supported: import"
                          " it in the program and pass what is needed of it in the namespace")

    def __getattr__(self, name: str) -> Any:
        return self.look(name)


class XSys:
    """`import sys` in exec'd code: what a program without it can use of sys."""

    def __getattr__(self, name: str) -> Any:
        if name == "stdout":
            return sys.stdout
        if name == "stderr":
            return sys.stderr
        if name == "stdin":
            return sys.stdin
        if name == "argv":
            return sys.argv
        if name == "path":
            return sys.path
        if name == "maxsize":
            return sys.maxsize
        if name == "maxunicode":
            return 0x10ffff
        if name == "byteorder":
            return sys.byteorder
        if name == "platform":
            return sys.platform
        if name == "version":
            return sys.version
        if name == "version_info":
            return sys.version_info
        if name == "exit":
            return _exit
        if name == "__name__":
            return "sys"
        raise AttributeError("module 'sys' has no attribute '" + name + "'")

    def __setattr__(self, name: str, value: Any) -> None:
        if name == "stdout":
            sys.stdout = value
        elif name == "stderr":
            sys.stderr = value
        else:
            raise AttributeError("sys." + name + " cannot be set inside exec()")

    def __repr__(self) -> str:
        return "<module 'sys' (built-in)>"


def _exit(code: Any = None) -> Any:
    raise SystemExit(code)


SYS: Any = XSys()


STDLIB = {"abc", "argparse", "array", "ast", "asyncio", "base64", "binascii", "bisect", "builtins",
          "calendar", "cmath", "codecs", "collections", "concurrent", "configparser", "contextlib",
          "copy", "csv", "ctypes", "dataclasses", "datetime", "decimal", "difflib", "dis", "email",
          "enum", "errno", "fcntl", "fnmatch", "fractions", "functools", "gc", "getpass", "glob",
          "gzip", "hashlib", "heapq", "hmac", "html", "http", "importlib", "inspect", "io",
          "ipaddress", "itertools", "json", "keyword", "linecache", "locale", "logging", "math",
          "multiprocessing", "numbers", "operator", "os", "pathlib", "pickle", "platform",
          "pprint", "queue", "random", "re", "secrets", "select", "shlex", "shutil", "signal",
          "socket", "sqlite3", "ssl", "stat", "statistics", "string", "struct", "subprocess",
          "sys", "sysconfig", "tempfile", "textwrap", "threading", "time", "timeit", "tkinter",
          "token", "tokenize", "traceback", "types", "typing", "unicodedata", "unittest", "urllib",
          "uuid", "warnings", "weakref", "xml", "zipfile", "zlib", "zoneinfo"}


class XImport(XNode):

    def __init__(self, module: str, names: list, scope: Any):
        self.module: str = module
        self.names: list = names    # (name, target); empty: import module as target
        self.target: Any = None
        self.root: Any = None       # `import a.b` binds a

    def held(self, fr: XFrame) -> bool:
        """Does the namespace have each name of `from m import a, b as c`?"""
        for name, target in self.names:
            if not isinstance(target, XName) or target.name not in fr.l and target.name not in fr.g:
                return False
        return True

    def ex(self, fr: XFrame) -> int:
        m: Any = None
        root = self.module.split(".")[0]
        if _pxxown.find(self.module):
            own = _pxxown.OwnModule(self.module)
            for name, target in self.names:
                if not own._pxx_has(name) and not _pxxown.find(self.module + "." + name):
                    raise ImportError("cannot import name '" + name + "' from '" + self.module + "'")
                node: XNode = target
                node.store(fr, own.__getattr__(name))
            if self.target is not None:
                self.target.store(fr, own)
            elif self.root is not None:
                self.root.store(fr, _pxxown.OwnModule(root))
            return NORMAL
        if root in fr.l:
            m = fr.l[root]
        elif root in fr.g:
            m = fr.g[root]
        elif root == "sys":
            m = SYS
        elif self.names and (root in STDLIB or "_pxx_doctest" in fr.g) and self.held(fr):
            return NORMAL
        elif root in STDLIB:
            m = XModule(root)
        else:
            e = ModuleNotFoundError("No module named '" + root + "'")
            raise e
        for part in self.module.split(".")[1:]:
            if self.names or self.target is not None:
                m = _pxxattr.attr(m, part)
        if self.names:
            for name, target in self.names:
                if isinstance(m, XModule):
                    m.look(name)
                if not _pxxattr.has_attr(m, name):
                    raise ImportError("cannot import name '" + name + "' from '" + self.module + "'")
                node: XNode = target
                node.store(fr, _pxxattr.attr(m, name))
        elif self.target is not None:
            self.target.store(fr, m)
        return NORMAL


class XDef(XNode):
    def __init__(self, code: Any, target: XNode, wraps: list):
        self.code: Any = code
        self.target: XNode = target
        self.wraps: list = wraps

    def ex(self, fr: XFrame) -> int:
        self.target.store(fr, _decorated(self.wraps, fr, _make_function(self.code, fr)))
        return NORMAL


def _decorated(wraps: list, fr: XFrame, f: Any) -> Any:
    marks: list = []
    for w in wraps:
        node: XNode = w
        marks.append(node.ev(fr))
    for m in reversed(marks):
        f = m(f)
    return f


class XClassDef(XNode):
    def __init__(self, name: str, bases: list, names: list, vals: list, body: XNode,
                 target: XNode, wraps: list, doc: Any, qual: str):
        self.name: str = name
        self.bases: list = bases
        self.names: list = names
        self.vals: list = vals
        self.body: XNode = body
        self.target: XNode = target
        self.wraps: list = wraps
        self.doc: Any = doc
        self.qual: str = qual

    def ex(self, fr: XFrame) -> int:
        bases = _gather(self.bases, fr)
        kw: dict = {}
        for i in range(len(self.names)):
            node: XNode = self.vals[i]
            kw[self.names[i]] = node.ev(fr)
        space: dict = {"__module__": fr.g.get("__name__", "builtins"), "__qualname__": self.qual}
        if self.doc is not None:
            space["__doc__"] = self.doc
        up: Any = fr if fr.fn is not None else fr.up
        inner = XFrame(fr.g, space, up)
        inner.gm = fr.gm
        self.body.ex(inner)
        c = XClass(self.name, bases, space)
        for k in space:
            v: Any = space[k]
            f: Any = _plain(v)
            if isinstance(f, function):
                f.owner = c
            if isinstance(v, XProperty):
                for g in (v.fget, v.fset, v.fdel):
                    if isinstance(g, function):
                        g.owner = c
        for k in space:
            v = space[k]
            if isinstance(v, XObj) and v.xclass.find("__set_name__") is not None:
                _pxxattr.attr(v, "__set_name__")(c, k)
        for b in c.mro[1:]:
            if isinstance(b, XClass) and "__init_subclass__" in b.space:
                hook: Any = _plain(b.space["__init_subclass__"])
                hook(c, **kw)
                break
        self.target.store(fr, _decorated(self.wraps, fr, c))
        return NORMAL


def _plain(v: Any) -> Any:
    if isinstance(v, XMethod):
        return v.f
    return v


# -- functions -------------------------------------------------------------


class XCode:
    """A def or lambda: its parameters and its body."""

    def __init__(self, name: str, qual: str):
        self.name: str = name
        self.qual: str = qual
        self.names: list = []       # positional parameters
        self.posonly: int = 0
        self.defaults: list = []    # nodes, for the last ones
        self.star: str = ""
        self.kwonly: list = []
        self.kwdefaults: list = []  # a node or None each
        self.starstar: str = ""
        self.body: Any = None
        self.expr: Any = None       # a lambda's
        self.yields: bool = False
        self.doc: Any = None
        self.notes: list = []


def _make_function(code: Any, fr: XFrame) -> Any:
    defaults: list = []
    for d in code.defaults:
        node: XNode = d
        defaults.append(node.ev(fr))
    kwd: dict = {}
    for i in range(len(code.kwonly)):
        k: Any = code.kwdefaults[i]
        if k is not None:
            kwd[code.kwonly[i]] = k.ev(fr)
    up: Any = fr
    while up is not None and up.fn is None:
        up = up.up
    return function(code, fr.g, up, defaults, kwd)


def _and_list(names: list) -> str:
    q = ["'" + n + "'" for n in names]
    if len(q) == 1:
        return q[0]
    if len(q) == 2:
        return q[0] + " and " + q[1]
    return ", ".join(q[:-1]) + ", and " + q[-1]


class function:
    def __init__(self, code: Any, g: Any, up: Any, defaults: list, kwd: dict):
        self.code: Any = code
        self.g: Any = g
        self.gm: Any = None if type(g) is dict else g
        self.up: Any = up
        self.defaults: list = defaults
        self.kwd: dict = kwd
        self.names: list = code.names
        self.owner: Any = None
        self.__name__ = code.name
        self.__qualname__ = code.qual
        self.__doc__ = code.doc
        self.__module__ = g.get("__name__", "builtins")

    def __repr__(self) -> str:
        return "<function " + self.__qualname__ + " at " + hex(id(self)) + ">"

    def __call__(self, *args, **kwargs) -> Any:
        return self.call(list(args), kwargs)

    def call(self, args: list, kwargs: Any) -> Any:
        code: Any = self.code
        l: dict = {}
        names = self.names
        n = len(names)
        given = len(args)
        if given == n and not kwargs and not code.kwonly and not code.star and not code.starstar:
            for i in range(n):
                l[names[i]] = args[i]
        else:
            self.bind(l, args, kwargs)
        fr = XFrame(self.g, l, self.up)
        fr.fn = self
        fr.gm = self.gm
        if code.expr is not None:
            e: XNode = code.expr
            return e.ev(fr)
        if code.yields:
            return _generate(code.body, fr)
        b: XNode = code.body
        if b.ex(fr) == RETURN:
            return fr.ret
        return None

    def bind(self, l: dict, args: list, kwargs: Any):
        code: Any = self.code
        names = self.names
        n = len(names)
        given = len(args)
        for i in range(min(n, given)):
            l[names[i]] = args[i]
        if code.star:
            l[code.star] = tuple(args[n:])
        rest: dict = {}
        wrong: list = []
        for k in kwargs:
            if k in code.kwonly or (k in names and names.index(k) >= code.posonly):
                if k in l:
                    raise TypeError(self.__qualname__ + "() got multiple values for argument '" + k + "'")
                l[k] = kwargs[k]
            elif code.starstar:
                rest[k] = kwargs[k]
            elif k in names:
                wrong.append(k)
            else:
                raise TypeError(self.__qualname__ + "() got an unexpected keyword argument '" + k + "'")
        if wrong:
            raise TypeError(self.__qualname__ + "() got some positional-only arguments passed as"
                            " keyword arguments: '" + ", ".join(wrong) + "'")
        if given > n and not code.star:
            low = n - len(self.defaults)
            takes = str(n)
            if self.defaults:
                takes = "from " + str(low) + " to " + str(n)
            raise TypeError(self.__qualname__ + "() takes " + takes + " positional argument" +
                            ("" if n == 1 and not self.defaults else "s") + " but " + str(given) +
                            (" was given" if given == 1 else " were given"))
        first = n - len(self.defaults)
        missing: list = []
        for i in range(n):
            if names[i] not in l:
                if i >= first:
                    l[names[i]] = self.defaults[i - first]
                else:
                    missing.append(names[i])
        kind = "positional"
        if not missing:
            kind = "keyword-only"
            for k in code.kwonly:
                if k not in l:
                    if k in self.kwd:
                        l[k] = self.kwd[k]
                    else:
                        missing.append(k)
        if missing:
            raise TypeError(self.__qualname__ + "() missing " + str(len(missing)) + " required " +
                            kind + " argument" + ("" if len(missing) == 1 else "s") + ": " +
                            _and_list(missing))
        if code.starstar:
            l[code.starstar] = rest


def _generate(body: Any, fr: XFrame) -> Any:
    how = yield from body.exg(fr)
    if how == RETURN:
        return fr.ret
    return None


class method:
    """A function bound to the instance or class it was read from."""

    def __init__(self, f: Any, me: Any):
        self.__func__ = f
        self.__self__ = me

    def __call__(self, *args, **kwargs) -> Any:
        f: Any = self.__func__
        if isinstance(f, function):
            return f.call([self.__self__] + list(args), kwargs)
        return f(self.__self__, *args, **kwargs)

    def __eq__(self, other: Any) -> bool:
        return isinstance(other, method) and self.__func__ is other.__func__ and \
            self.__self__ is other.__self__

    def __hash__(self) -> int:
        return id(self.__func__) ^ id(self.__self__)

    def __getattr__(self, name: str) -> Any:
        return _pxxattr.attr(self.__func__, name)

    def __repr__(self) -> str:
        return "<bound method " + self.__func__.__qualname__ + " of " + repr(self.__self__) + ">"


class XMethod:
    """staticmethod and classmethod"""

    def __init__(self, f: Any, of_class: bool):
        self.f: Any = f
        self.of_class: bool = of_class

    def __call__(self, *args, **kwargs) -> Any:
        return self.f(*args, **kwargs)


class XProperty:
    def __init__(self, fget: Any = None, fset: Any = None, fdel: Any = None, doc: Any = None):
        self.fget: Any = fget
        self.fset: Any = fset
        self.fdel: Any = fdel
        self.__doc__ = doc

    def getter(self, f: Any) -> Any:
        return XProperty(f, self.fset, self.fdel)

    def setter(self, f: Any) -> Any:
        return XProperty(self.fget, f, self.fdel)

    def deleter(self, f: Any) -> Any:
        return XProperty(self.fget, self.fset, f)


# -- classes ---------------------------------------------------------------


def _merge(lists: list, name: str) -> list:
    out: list = []
    lists = [list(x) for x in lists if x]
    while lists:
        pick: Any = None
        for x in lists:
            pick = x[0]
            for y in lists:
                if _index(y, pick) > 0:
                    pick = None
                    break
            if pick is not None:
                break
        if pick is None:
            raise TypeError("Cannot create a consistent method resolution order (MRO) for bases " +
                            name)
        out.append(pick)
        for x in lists:
            if x[0] is pick:
                del x[0]
        lists = [x for x in lists if x]
    return out


def _index(items: list, what: Any) -> int:
    for i in range(len(items)):
        if items[i] is what:
            return i
    return -1


class XClass:
    def __init__(self, name: str, bases: Any, space: dict):
        self.__name__ = name
        self.space: dict = space
        self.mro: list = []
        self.native: Any = None     # the compiled exception it derives from
        real: list = []
        seqs: list = []
        for b in bases:
            if isinstance(b, XClass):
                real.append(b)
                seqs.append(b.mro)
                if b.native is not None:
                    self.native = b.native
            elif b is object:
                pass
            elif isinstance(b, type) and _is_exception(b):
                self.native = b
            else:
                raise TypeError("exec'd code cannot derive a class from the compiled class '" +
                                _type_of_class(b) + "'")
        self.bases: list = real
        self.mro = [self] + _merge(seqs + [real], ", ".join([b.__name__ for b in real]))

    def find(self, name: str) -> Any:
        # (value,) or None
        for c in self.mro:
            if name in c.space:
                return (c.space[name],)
        return None

    def __call__(self, *args, **kwargs) -> Any:
        o: Any = None
        if self.native is not None:
            o = XError(self)
        else:
            o = XObj(self)
        maker: Any = self.find("__new__")
        if maker is not None:
            f: Any = _plain(maker[0])
            o = f(self, *args, **kwargs)
            if not (isinstance(o, XObj) or isinstance(o, XError)) or self not in o.xclass.mro:
                return o
        init: Any = self.find("__init__")
        if init is not None:
            g: Any = init[0]
            if g(o, *args, **kwargs) is not None:
                raise TypeError("__init__() should return None")
            if self.native is not None and not o.args:
                o.args = args
        elif self.native is not None:
            o.args = args
        elif (args or kwargs) and maker is None:
            raise TypeError(self.__name__ + "() takes no arguments")
        return o

    def __getattr__(self, name: str) -> Any:
        return self.look(name)

    def look(self, name: str) -> Any:
        hit: Any = self.find(name)
        if hit is not None:
            v: Any = hit[0]
            if isinstance(v, XMethod):
                if v.of_class:
                    return method(v.f, self)
                return v.f
            return v
        if name == "__name__":
            return self.__name__
        if name == "__qualname__":
            return self.space.get("__qualname__", self.__name__)
        if name == "__class__":
            return type
        if name == "__mro__":
            return tuple(self.mro)
        if name == "__bases__":
            return tuple(self.bases)
        if name == "__dict__":
            return self.space
        if name == "__doc__":
            return None
        raise AttributeError("type object '" + self.__name__ + "' has no attribute '" + name + "'")

    def __setattr__(self, name: str, v: Any):
        if name in ("space", "mro", "native", "bases", "__name__"):
            object.__setattr__(self, name, v)
        else:
            self.space[name] = v

    def __delattr__(self, name: str):
        if name not in self.space:
            raise AttributeError("type object '" + self.__name__ + "' has no attribute '" +
                                 name + "'")
        del self.space[name]

    def __repr__(self) -> str:
        return "<class '" + str(self.space.get("__module__", "")) + "." + \
            str(self.space.get("__qualname__", self.__name__)) + "'>"


def _type_of_class(b: Any) -> str:
    if _pxxattr.has_attr(b, "__name__"):
        return str(_pxxattr.attr(b, "__name__"))
    return str(b)


def _is_exception(b: Any) -> bool:
    try:
        return issubclass(b, BaseException)
    except TypeError:
        return False


def _native_kin(c: Any, what: Any) -> bool:
    if what is object:
        return True
    for k in c.mro:
        if k.native is not None and (k.native is what or issubclass(k.native, what)):
            return True
    return False


def _read(o: Any, cls: Any, d: Any, name: str) -> Any:
    # o.name for an instance of an exec'd class; (value,) or None
    hit: Any = cls.find(name)
    if hit is not None:
        v: Any = hit[0]
        if isinstance(v, XProperty):
            if v.fget is None:
                raise AttributeError("property '" + name + "' of '" + cls.__name__ +
                                     "' object has no getter")
            return (v.fget(o),)
        if name in d:
            return (d[name],)
        if isinstance(v, function):
            return (method(v, o),)
        if isinstance(v, XMethod):
            if v.of_class:
                return (method(v.f, cls),)
            return (v.f,)
        if isinstance(v, XObj) and v.xclass.find("__get__") is not None:
            return (_pxxattr.attr(v, "__get__")(o, cls),)
        return (v,)
    if name in d:
        return (d[name],)
    if name == "__class__":
        return (cls,)
    if name == "__dict__":
        return (d,)
    if name == "__doc__":
        return (None,)
    if name == "__module__":
        return (cls.space.get("__module__", None),)
    fall: Any = cls.find("__getattr__")
    if fall is not None:
        return (fall[0](o, name),)
    if name == "args" and isinstance(o, XError):
        return (o.args,)
    if name == "__cause__" or name == "__context__" or name == "__traceback__" or \
            name == "__notes__" or name == "with_traceback" or name == "add_note":
        if isinstance(o, XError):
            return (_pxxattr.attr(o, name),)
    m: Any = _inherited(o, name)
    if m is not None:
        return (m,)
    return None


def _write(o: Any, cls: Any, d: Any, name: str, v: Any):
    own: Any = cls.find("__setattr__")
    if own is not None:
        own[0](o, name, v)
        return
    _write_plain(o, cls, d, name, v)


def _write_plain(o: Any, cls: Any, d: Any, name: str, v: Any):
    hit: Any = cls.find(name)
    if hit is not None:
        if isinstance(hit[0], XProperty):
            if hit[0].fset is None:
                raise AttributeError("property '" + name + "' of '" + cls.__name__ +
                                     "' object has no setter")
            hit[0].fset(o, v)
            return
        if isinstance(hit[0], XObj) and hit[0].xclass.find("__set__") is not None:
            _pxxattr.attr(hit[0], "__set__")(o, v)
            return
    d[name] = v


class XObj:
    """An instance of an exec'd class; the special methods ask its class."""

    def __init__(self, cls: Any):
        object.__setattr__(self, "xclass", cls)
        object.__setattr__(self, "xdict", {})

    def __getattr__(self, name: str) -> Any:
        return self.look(name)

    def names(self) -> Any:
        return self.xdict

    def look(self, name: str) -> Any:
        hit: Any = _read(self, self.xclass, self.xdict, name)
        if hit is None:
            raise AttributeError("'" + self.xclass.__name__ + "' object has no attribute '" +
                                 name + "'")
        return hit[0]

    def __setattr__(self, name: str, v: Any):
        _write(self, self.xclass, self.xdict, name, v)

    def __delattr__(self, name: str):
        own: Any = self.xclass.find("__delattr__")
        if own is not None:
            own[0](self, name)
            return
        if name not in self.xdict:
            raise AttributeError("'" + self.xclass.__name__ + "' object has no attribute '" +
                                 name + "'")
        del self.xdict[name]

    def has(self, name: str) -> bool:
        return self.xclass.find(name) is not None

    def ask(self, name: str, what: str, *args) -> Any:
        hit: Any = self.xclass.find(name)
        if hit is None or hit[0] is None:
            raise TypeError(what)
        return hit[0](self, *args)

    def quoted(self) -> str:
        return "'" + self.xclass.__name__ + "' object"

    def __repr__(self) -> str:
        if self.has("__repr__"):
            return self.ask("__repr__", "")
        return "<" + str(self.xclass.space.get("__module__", "")) + "." + self.xclass.__name__ + \
            " object at " + hex(id(self)) + ">"

    def __str__(self) -> str:
        if self.has("__str__"):
            return self.ask("__str__", "")
        return self.__repr__()

    def __format__(self, spec: str) -> str:
        if self.has("__format__"):
            return self.ask("__format__", "", spec)
        if spec:
            raise TypeError("unsupported format string passed to " + self.xclass.__name__ +
                            ".__format__")
        return self.__str__()

    def __bool__(self) -> bool:
        if self.has("__bool__"):
            return self.ask("__bool__", "")
        if self.has("__len__"):
            return self.ask("__len__", "") != 0
        return True

    def __len__(self) -> int:
        return self.ask("__len__", "object of type '" + self.xclass.__name__ + "' has no len()")

    def __hash__(self) -> int:
        if self.has("__hash__"):
            return self.ask("__hash__", "unhashable type: '" + self.xclass.__name__ + "'")
        if self.has("__eq__"):
            raise TypeError("unhashable type: '" + self.xclass.__name__ + "'")
        return id(self) // 16

    def __call__(self, *args, **kwargs) -> Any:
        hit: Any = self.xclass.find("__call__")
        if hit is None:
            raise TypeError(self.quoted() + " is not callable")
        return hit[0](self, *args, **kwargs)

    def __getitem__(self, i: Any) -> Any:
        return self.ask("__getitem__", self.quoted() + " is not subscriptable", i)

    def __setitem__(self, i: Any, v: Any):
        self.ask("__setitem__", self.quoted() + " does not support item assignment", i, v)

    def __delitem__(self, i: Any):
        self.ask("__delitem__", self.quoted() + " does not support item deletion", i)

    def __contains__(self, v: Any) -> bool:
        if self.has("__contains__"):
            r: Any = self.ask("__contains__", "", v)
            return bool(r)
        for x in _iterate(self):
            if x is v or x == v:
                return True
        return False

    def __iter__(self) -> Any:
        return _walk(self)

    def __next__(self) -> Any:
        return self.ask("__next__", self.quoted() + " is not an iterator")

    def __enter__(self) -> Any:
        return self.ask("__enter__", self.quoted() + " does not support the context manager protocol")

    def __exit__(self, t: Any, e: Any, tb: Any) -> Any:
        return self.ask("__exit__", self.quoted() + " does not support the context manager protocol"
                        " (missed __exit__ method)", t, e, tb)

    def __eq__(self, other: Any) -> Any:
        r: Any = self.try_op("__eq__", other)
        if r is NotImplemented:
            if isinstance(other, XObj):
                r = other.try_op("__eq__", self)
            if r is NotImplemented:
                return self is other
        return r

    def __ne__(self, other: Any) -> Any:
        r: Any = self.try_op("__ne__", other)
        if r is NotImplemented:
            return not self.__eq__(other)
        return r

    def try_op(self, name: str, other: Any) -> Any:
        hit: Any = self.xclass.find(name)
        if hit is None:
            return NotImplemented
        return hit[0](self, other)

    def order(self, name: str, mirror: str, sign: str, other: Any) -> Any:
        r: Any = self.try_op(name, other)
        if r is NotImplemented and isinstance(other, XObj):
            r = other.try_op(mirror, self)
        if r is NotImplemented:
            raise TypeError("'" + sign + "' not supported between instances of '" +
                            self.xclass.__name__ + "' and '" + _type_name(other) + "'")
        return r

    def __lt__(self, other: Any) -> Any:
        return self.order("__lt__", "__gt__", "<", other)

    def __gt__(self, other: Any) -> Any:
        return self.order("__gt__", "__lt__", ">", other)

    def __le__(self, other: Any) -> Any:
        return self.order("__le__", "__ge__", "<=", other)

    def __ge__(self, other: Any) -> Any:
        return self.order("__ge__", "__le__", ">=", other)

    def arith(self, name: str, sign: str, other: Any) -> Any:
        r: Any = self.try_op("__" + name + "__", other)
        if r is NotImplemented and isinstance(other, XObj):
            r = other.try_op("__r" + name + "__", self)
        if r is NotImplemented:
            raise TypeError("unsupported operand type(s) for " + sign + ": '" +
                            self.xclass.__name__ + "' and '" + _type_name(other) + "'")
        return r

    def rarith(self, name: str, sign: str, other: Any) -> Any:
        r: Any = self.try_op("__r" + name + "__", other)
        if r is NotImplemented:
            raise TypeError("unsupported operand type(s) for " + sign + ": '" +
                            _type_name(other) + "' and '" + self.xclass.__name__ + "'")
        return r

    def __add__(self, o: Any) -> Any:
        return self.arith("add", "+", o)

    def __radd__(self, o: Any) -> Any:
        return self.rarith("add", "+", o)

    def __sub__(self, o: Any) -> Any:
        return self.arith("sub", "-", o)

    def __rsub__(self, o: Any) -> Any:
        return self.rarith("sub", "-", o)

    def __mul__(self, o: Any) -> Any:
        return self.arith("mul", "*", o)

    def __rmul__(self, o: Any) -> Any:
        return self.rarith("mul", "*", o)

    def __truediv__(self, o: Any) -> Any:
        return self.arith("truediv", "/", o)

    def __rtruediv__(self, o: Any) -> Any:
        return self.rarith("truediv", "/", o)

    def __floordiv__(self, o: Any) -> Any:
        return self.arith("floordiv", "//", o)

    def __rfloordiv__(self, o: Any) -> Any:
        return self.rarith("floordiv", "//", o)

    def __mod__(self, o: Any) -> Any:
        return self.arith("mod", "%", o)

    def __rmod__(self, o: Any) -> Any:
        return self.rarith("mod", "%", o)

    def __pow__(self, o: Any) -> Any:
        return self.arith("pow", "** or pow()", o)

    def __rpow__(self, o: Any) -> Any:
        return self.rarith("pow", "** or pow()", o)

    def __and__(self, o: Any) -> Any:
        return self.arith("and", "&", o)

    def __rand__(self, o: Any) -> Any:
        return self.rarith("and", "&", o)

    def __or__(self, o: Any) -> Any:
        return self.arith("or", "|", o)

    def __ror__(self, o: Any) -> Any:
        return self.rarith("or", "|", o)

    def __xor__(self, o: Any) -> Any:
        return self.arith("xor", "^", o)

    def __rxor__(self, o: Any) -> Any:
        return self.rarith("xor", "^", o)

    def __lshift__(self, o: Any) -> Any:
        return self.arith("lshift", "<<", o)

    def __rshift__(self, o: Any) -> Any:
        return self.arith("rshift", ">>", o)

    def __matmul__(self, o: Any) -> Any:
        return self.arith("matmul", "@", o)

    def __neg__(self) -> Any:
        return self.ask("__neg__", "bad operand type for unary -: '" + self.xclass.__name__ + "'")

    def __pos__(self) -> Any:
        return self.ask("__pos__", "bad operand type for unary +: '" + self.xclass.__name__ + "'")

    def __invert__(self) -> Any:
        return self.ask("__invert__", "bad operand type for unary ~: '" + self.xclass.__name__ + "'")

    def __abs__(self) -> Any:
        return self.ask("__abs__", "bad operand type for abs(): '" + self.xclass.__name__ + "'")

    def __int__(self) -> Any:
        return self.ask("__int__", "int() argument must be a string, a bytes-like object or a real"
                        " number, not '" + self.xclass.__name__ + "'")

    def __float__(self) -> Any:
        return self.ask("__float__", "float() argument must be a string or a real number, not '" +
                        self.xclass.__name__ + "'")


class XError(Exception):
    """An instance of an exec'd exception class."""

    def __init__(self, cls: Any):
        Exception.__init__(self)
        object.__setattr__(self, "xclass", cls)
        object.__setattr__(self, "xdict", {})

    def __getattr__(self, name: str) -> Any:
        return self.look(name)

    def names(self) -> Any:
        return self.xdict

    def look(self, name: str) -> Any:
        hit: Any = _read(self, self.xclass, self.xdict, name)
        if hit is None:
            raise AttributeError("'" + self.xclass.__name__ + "' object has no attribute '" +
                                 name + "'")
        return hit[0]

    def __setattr__(self, name: str, v: Any):
        if name == "args" or name.startswith("__"):
            object.__setattr__(self, name, v)
        else:
            _write(self, self.xclass, self.xdict, name, v)

    def __str__(self) -> str:
        hit: Any = self.xclass.find("__str__")
        if hit is not None:
            return hit[0](self)
        if len(self.args) == 0:
            return ""
        if len(self.args) == 1:
            return str(self.args[0])
        return str(self.args)

    def __repr__(self) -> str:
        hit: Any = self.xclass.find("__repr__")
        if hit is not None:
            return hit[0](self)
        return self.xclass.__name__ + "(" + ", ".join([repr(a) for a in self.args]) + ")"


def _inherited(me: Any, name: str) -> Any:
    # what `object` has for every instance
    if name == "__init__":
        return method(_base_init, me)
    if name == "__new__":
        return _base_new
    if name == "__setattr__":
        return method(_base_setattr, me)
    if name == "__delattr__":
        return method(_base_delattr, me)
    if name == "__getattribute__":
        return method(_base_getattr, me)
    if name == "__init_subclass__":
        return _nothing
    if name == "__repr__":
        return method(_base_repr, me)
    if name == "__str__":
        return method(_base_str, me)
    if name == "__eq__":
        return method(_base_eq, me)
    if name == "__hash__":
        return method(_base_hash, me)
    return None


class XSuperObj:
    def __init__(self, cls: Any, me: Any):
        object.__setattr__(self, "cls", cls)
        object.__setattr__(self, "me", me)

    def __getattr__(self, name: str) -> Any:
        return self.look(name)

    def look(self, name: str) -> Any:
        me: Any = self.me
        kind: Any = me if isinstance(me, XClass) else me.xclass
        after = False
        for c in kind.mro:
            if c is self.cls:
                after = True
            elif after and name in c.space:
                v: Any = c.space[name]
                if isinstance(v, XProperty):
                    return v.fget(me)
                if isinstance(v, XMethod):
                    return method(v.f, kind) if v.of_class else v.f
                if isinstance(v, function):
                    return method(v, me)
                return v
        m: Any = _inherited(me, name)
        if m is not None:
            return m
        raise AttributeError("'super' object has no attribute '" + name + "'")


def _nothing(*args, **kwargs):
    return None


def _base_init(me: Any, *args, **kwargs):
    if isinstance(me, XError):
        me.args = args
    elif args or kwargs:
        raise TypeError("object.__init__() takes exactly one argument (the instance to initialize)")


def _base_new(cls: Any, *args, **kwargs) -> Any:
    if cls.native is not None:
        return XError(cls)
    return XObj(cls)


def _base_setattr(me: Any, name: str, v: Any):
    _write_plain(me, me.xclass, _vars(me), name, v)


def _base_delattr(me: Any, name: str):
    d: Any = _vars(me)
    if name not in d:
        raise AttributeError("'" + me.xclass.__name__ + "' object has no attribute '" + name + "'")
    del d[name]


def _base_getattr(me: Any, name: str) -> Any:
    return _get(me, name)


def _base_eq(me: Any, other: Any) -> Any:
    if me is other:
        return True
    return NotImplemented


def _base_hash(me: Any) -> int:
    return id(me) // 16


def _base_repr(me: Any) -> str:
    if isinstance(me, XError):
        return me.xclass.__name__ + "(" + ", ".join([repr(a) for a in me.args]) + ")"
    return "<" + str(me.xclass.space.get("__module__", "")) + "." + me.xclass.__name__ + \
        " object at " + hex(id(me)) + ">"


def _base_str(me: Any) -> str:
    if isinstance(me, XError):
        if len(me.args) == 1:
            return str(me.args[0])
        return str(me.args) if me.args else ""
    return repr(me)


# -- iteration, types and the builtins that need to know exec'd classes ----


def _walk(o: Any) -> Any:
    if o.has("__iter__"):
        it: Any = o.ask("__iter__", "")
        if it is o or isinstance(it, XObj):
            step: Any = it
            while True:
                try:
                    v: Any = step.ask("__next__", "iter() returned non-iterator of type '" +
                                      step.xclass.__name__ + "'")
                except StopIteration:
                    return
                yield v
        for x in it:
            yield x
        return
    if not o.has("__getitem__"):
        raise TypeError(o.quoted() + " is not iterable")
    i = 0
    while True:
        try:
            w: Any = o.ask("__getitem__", "", i)
        except IndexError:
            return
        yield w
        i = i + 1


def _iterate(v: Any) -> Any:
    if isinstance(v, XObj):
        if not v.has("__iter__") and not v.has("__getitem__"):
            raise TypeError(v.quoted() + " is not iterable")
        return _walk(v)
    return v


def _type_name(v: Any) -> str:
    if isinstance(v, XObj) or isinstance(v, XError):
        return v.xclass.__name__
    if isinstance(v, XClass):
        return "type"
    return type(v).__name__


def _type(o: Any, *more) -> Any:
    if len(more) == 2:
        c = XClass(o, more[0], dict(more[1]))
        for k in c.space:
            f: Any = _plain(c.space[k])
            if isinstance(f, function):
                f.owner = c
        return c
    if isinstance(o, XObj) or isinstance(o, XError):
        return o.xclass
    if isinstance(o, XClass):
        return type
    return type(o)


def _isinstance(o: Any, t: Any) -> bool:
    if type(t) is tuple:
        for x in t:
            if _isinstance(o, x):
                return True
        return False
    if t is _type or t is type:
        return isinstance(o, XClass) or isinstance(o, type)
    if isinstance(t, XClass):
        return (isinstance(o, XObj) or isinstance(o, XError)) and t in o.xclass.mro
    if isinstance(o, XObj):
        return t is object
    if isinstance(o, XError):
        return _native_kin(o.xclass, t)
    return isinstance(o, t)


def _issubclass(c: Any, t: Any) -> bool:
    if type(t) is tuple:
        for x in t:
            if _issubclass(c, x):
                return True
        return False
    if isinstance(c, XClass):
        if isinstance(t, XClass):
            return t in c.mro
        return _native_kin(c, t)
    if isinstance(t, XClass):
        return False
    return issubclass(c, t)


def _callable(o: Any) -> bool:
    if isinstance(o, XObj):
        return o.has("__call__")
    return callable(o)


def _getattr(o: Any, name: str, *dflt) -> Any:
    if not dflt:
        return _get(o, name)
    try:
        return _get(o, name)
    except AttributeError:
        return dflt[0]


def _hasattr(o: Any, name: str) -> bool:
    if isinstance(o, XObj) or isinstance(o, XError) or isinstance(o, XClass):
        try:
            _get(o, name)
            return True
        except AttributeError:
            return False
    return _pxxattr.has_attr(o, name)


def _setattr(o: Any, name: str, v: Any):
    _pxxattr.set_attr(o, name, v)


def _delattr(o: Any, name: str):
    _pxxattr.del_attr(o, name)


def _vars(o: Any) -> Any:
    if isinstance(o, XObj):
        return o.names()
    if isinstance(o, XError):
        return o.names()
    if isinstance(o, XClass):
        return o.space
    return vars(o)


def _dir(o: Any) -> Any:
    if isinstance(o, XObj) or isinstance(o, XClass):
        found = {}
        c: Any = o
        if isinstance(o, XObj):
            for k in o.xdict:
                found[k] = 1
            c = o.xclass
        for m in c.mro:
            for k in m.space:
                found[k] = 1
        return sorted(found)
    return dir(o)


def _property(fget: Any = None, fset: Any = None, fdel: Any = None, doc: Any = None) -> Any:
    return XProperty(fget, fset, fdel, doc)


def _staticmethod(f: Any) -> Any:
    return XMethod(f, False)


def _classmethod(f: Any) -> Any:
    return XMethod(f, True)


def _super(cls: Any, me: Any) -> Any:
    return XSuperObj(cls, me)


def _range(*a) -> Any:
    if len(a) == 1:
        return range(a[0])
    if len(a) == 2:
        return range(a[0], a[1])
    if len(a) == 3:
        return range(a[0], a[1], a[2])
    raise TypeError("range expected " + ("at least 1 argument, got 0" if not a else
                                         "at most 3 arguments, got " + str(len(a))))


def _enumerate(it: Any, start: Any = 0) -> Any:
    return enumerate(_iterate(it), start)


def _sum(it: Any, start: Any = 0) -> Any:
    total: Any = start
    if type(start) is str:
        raise TypeError("sum() can't sum strings [use ''.join(seq) instead]")
    if type(start) is int:
        return sum(_iterate(it)) + start if start else sum(_iterate(it))
    for v in _iterate(it):
        total = total + v
    return total


def _extreme(name: str, want: bool, args: Any, key: Any, dflt: Any) -> Any:
    items: Any = args
    if len(args) == 0:
        raise TypeError(name + " expected at least 1 argument, got 0")
    if len(args) == 1:
        items = _iterate(args[0])
    best: Any = None
    mark: Any = None
    found = False
    for v in items:
        m: Any = v if key is None else key(v)
        if not found or (want and m > mark) or (not want and m < mark):
            best = v
            mark = m
            found = True
    if not found:
        if not dflt:
            raise ValueError(name + "() iterable argument is empty")
        return dflt[0]
    return best


def _max(*args, key: Any = None, **kw) -> Any:
    return _extreme("max", True, args, key, [kw["default"]] if "default" in kw else [])


def _min(*args, key: Any = None, **kw) -> Any:
    return _extreme("min", False, args, key, [kw["default"]] if "default" in kw else [])


def _pow(a: Any, b: Any, m: Any = None) -> Any:
    if m is None:
        return a ** b
    return pow(a, b, m)


def _open(name: Any, mode: Any = "r", buffering: Any = -1, encoding: Any = None,
          errors: Any = None, newline: Any = None) -> Any:
    return open(name, mode, encoding=encoding, errors=errors, newline=newline)


def _input(prompt: Any = "") -> Any:
    return input(prompt)


def _print(*args, sep: Any = " ", end: Any = "\n", file: Any = None, flush: Any = False):
    if sep is None:
        sep = " "
    if end is None:
        end = "\n"
    text = sep.join([str(a) for a in args]) + end
    if file is None:
        print(text, end="", flush=bool(flush))
    else:
        file.write(text)


def _iter(o: Any, *stop) -> Any:
    if stop:
        return iter(o, stop[0])
    if isinstance(o, XObj):
        if o.has("__iter__"):
            it: Any = o.ask("__iter__", "")
            return it
        return _iterate(o)
    return iter(o)


def _next(it: Any, *dflt) -> Any:
    try:
        if isinstance(it, XObj):
            return it.ask("__next__", it.quoted() + " is not an iterator")
        return next(it)
    except StopIteration:
        if dflt:
            return dflt[0]
        raise


def _list(it: Any = ()) -> Any:
    return list(_iterate(it))


def _tuple(it: Any = ()) -> Any:
    return tuple(_iterate(it))


def _divmod(a: Any, b: Any) -> Any:
    return (_binary("//", a, b), _binary("%", a, b))


def _reversed(o: Any) -> Any:
    if isinstance(o, XObj) and o.has("__reversed__"):
        return o.ask("__reversed__", "")
    return reversed(o)


def _eval(src: Any, g: Any = None, l: Any = None) -> Any:
    if g is None:
        raise TypeError("eval() inside exec'd code needs its globals")
    return run_eval(src, g, l)


def _exec(src: Any, g: Any = None, l: Any = None):
    if g is None:
        raise TypeError("exec() inside exec'd code needs its globals")
    run_exec(src, g, l)


def _format(v: Any, spec: Any = "") -> Any:
    if isinstance(v, XObj):
        return v.__format__(spec)
    return format(v, spec)


BUILTINS.update({
    "abs": abs, "all": all, "any": any, "ascii": ascii, "bin": bin, "bool": bool,
    "bytearray": bytearray, "bytes": bytes, "callable": _callable, "chr": chr,
    "classmethod": _classmethod, "complex": complex, "delattr": _delattr, "dict": dict,
    "dir": _dir, "divmod": _divmod, "enumerate": _enumerate, "eval": _eval, "exec": _exec,
    "filter": filter, "float": float, "format": _format, "frozenset": frozenset,
    "getattr": _getattr, "hasattr": _hasattr, "hash": hash, "hex": hex, "id": id,
    "input": _input, "int": int, "isinstance": _isinstance, "issubclass": _issubclass,
    "iter": _iter, "len": len, "list": list, "map": map, "max": _max, "memoryview": memoryview,
    "min": _min, "next": _next, "object": object, "oct": oct, "open": _open, "ord": ord,
    "pow": _pow, "print": _print, "property": _property, "range": _range, "repr": repr,
    "reversed": _reversed, "round": round, "set": set, "setattr": _setattr, "slice": slice,
    "sorted": sorted, "staticmethod": _staticmethod, "str": str, "sum": _sum, "super": _super,
    "tuple": tuple, "type": _type, "vars": _vars, "zip": zip,
    "Ellipsis": ..., "NotImplemented": NotImplemented, "__debug__": True,
    "ArithmeticError": ArithmeticError, "AssertionError": AssertionError,
    "AttributeError": AttributeError, "BaseException": BaseException,
    "BlockingIOError": BlockingIOError, "BrokenPipeError": BrokenPipeError,
    "BufferError": BufferError, "ChildProcessError": ChildProcessError,
    "ConnectionError": ConnectionError, "EOFError": EOFError, "Exception": Exception,
    "FileExistsError": FileExistsError, "FileNotFoundError": FileNotFoundError,
    "FloatingPointError": FloatingPointError, "GeneratorExit": GeneratorExit,
    "IOError": OSError, "ImportError": ImportError, "IndentationError": IndentationError,
    "IndexError": IndexError, "InterruptedError": InterruptedError,
    "IsADirectoryError": IsADirectoryError, "KeyError": KeyError,
    "KeyboardInterrupt": KeyboardInterrupt, "LookupError": LookupError,
    "MemoryError": MemoryError, "ModuleNotFoundError": ModuleNotFoundError,
    "NameError": NameError, "NotADirectoryError": NotADirectoryError,
    "NotImplementedError": NotImplementedError, "OSError": OSError,
    "OverflowError": OverflowError, "PermissionError": PermissionError,
    "RecursionError": RecursionError, "ReferenceError": ReferenceError,
    "RuntimeError": RuntimeError, "StopIteration": StopIteration, "SyntaxError": SyntaxError,
    "SystemError": SystemError, "SystemExit": SystemExit, "TimeoutError": TimeoutError,
    "TypeError": TypeError, "UnboundLocalError": UnboundLocalError,
    "UnicodeDecodeError": UnicodeDecodeError, "UnicodeEncodeError": UnicodeEncodeError,
    "UnicodeError": UnicodeError, "UserWarning": UserWarning, "ValueError": ValueError,
    "Warning": Warning, "ZeroDivisionError": ZeroDivisionError,
})


# -- the source as tokens --------------------------------------------------


def _syntax(text: str, line: int) -> Any:
    return SyntaxError(text, ("<string>", line, None, None))


def _indent(text: str, line: int) -> Any:
    return IndentationError(text, ("<string>", line, None, None))


OPS3 = ("**=", "//=", ">>=", "<<=", "...")
OPS2 = ("**", "//", ">>", "<<", "<=", ">=", "==", "!=", "->", "+=", "-=", "*=", "/=", "%=", "&=",
        "|=", "^=", "@=", ":=")
OPS1 = "+-*/%@&|^~<>()[]{},:.;="


class XToken:
    # kind: "n" name, "k" keyword, "#" number, "s" string, "f" f-string, "o" operator,
    # "nl", "in", "de", "end"
    def __init__(self, kind: str, text: str, value: Any, line: int):
        self.kind: str = kind
        self.text: str = text
        self.value: Any = value
        self.line: int = line


ESCAPES = {"n": "\n", "t": "\t", "r": "\r", "\\": "\\", "'": "'", '"': '"', "a": "\a",
           "b": "\b", "f": "\f", "v": "\v"}


def _unescape(s: str, is_bytes: bool, line: int) -> str:
    if "\\" not in s:
        return s
    out: list = []
    i = 0
    n = len(s)
    while i < n:
        c = s[i]
        if c != "\\" or i + 1 >= n:
            out.append(c)
            i = i + 1
            continue
        c = s[i + 1]
        i = i + 2
        if c == "\n":
            continue
        if c in ESCAPES:
            out.append(ESCAPES[c])
        elif c in "01234567":
            j = i
            while j < n and j < i + 2 and s[j] in "01234567":
                j = j + 1
            out.append(chr(int(s[i - 1:j], 8)))
            i = j
        elif c == "x" or (not is_bytes and (c == "u" or c == "U")):
            size = 2 if c == "x" else 4 if c == "u" else 8
            digits = s[i:i + size]
            try:
                if len(digits) != size:
                    raise ValueError("short")
                out.append(chr(int(digits, 16)))
            except ValueError:
                raise _syntax("(unicode error) 'unicodeescape' codec can't decode bytes in position"
                              " 0-1: truncated \\" + c + "X" * size + " escape", line)
            i = i + size
        else:
            out.append("\\" + c)
    return "".join(out)


class XLexer:
    def __init__(self, src: str, line: int):
        self.src: str = src
        self.line: int = line
        self.out: list = []
        self.open: Any = None       # a bracket that is never closed

    def put(self, kind: str, text: str, value: Any = None):
        self.out.append(XToken(kind, text, value, self.line))

    def run(self, inline: bool) -> list:
        s = self.src
        n = len(s)
        i = 0
        depth = 0
        indents = [0]
        fresh = not inline      # at the start of a logical line
        while i < n:
            if fresh:
                width = 0
                while i < n and (s[i] == " " or s[i] == "\t" or s[i] == "\f"):
                    if s[i] == "\t":
                        width = (width // 8 + 1) * 8
                    elif s[i] == " ":
                        width = width + 1
                    i = i + 1
                if i >= n:
                    break
                if s[i] == "#" or s[i] == "\n" or s[i] == "\r":
                    while i < n and s[i] != "\n":
                        i = i + 1
                    i = i + 1
                    self.line = self.line + 1
                    continue
                fresh = False
                if width > indents[-1]:
                    indents.append(width)
                    self.put("in", "")
                while width < indents[-1]:
                    indents.pop()
                    self.put("de", "")
                    if width > indents[-1]:
                        raise _indent("unindent does not match any outer indentation level",
                                      self.line)
            c = s[i]
            if c == "\n":
                if depth == 0 and not inline:
                    self.put("nl", "")
                    fresh = True
                self.line = self.line + 1
                i = i + 1
            elif c == " " or c == "\t" or c == "\r" or c == "\f":
                i = i + 1
            elif c == "#":
                while i < n and s[i] != "\n":
                    i = i + 1
            elif c == "\\" and i + 1 < n and (s[i + 1] == "\n" or s[i + 1:i + 3] == "\r\n"):
                i = s.index("\n", i) + 1
                self.line = self.line + 1
            elif c.isdigit() or (c == "." and i + 1 < n and s[i + 1].isdigit()):
                i = self.number(i)
            elif c == "'" or c == '"':
                i = self.text(i, "")
            elif c == "_" or c.isidentifier():
                j = i + 1
                while j < n and (s[j] == "_" or s[j].isalnum() or
                                 (s[j] > "\x7f" and ("a" + s[j]).isidentifier())):
                    j = j + 1
                word = s[i:j]
                if j < n and (s[j] == "'" or s[j] == '"') and len(word) <= 2 and \
                        word.lower() in ("r", "b", "u", "f", "rb", "br", "fr", "rf"):
                    i = self.text(j, word.lower())
                else:
                    if word in KEYWORDS:
                        self.put("k", word)
                    else:
                        self.put("n", word)
                    i = j
            else:
                op = s[i:i + 3]
                if op not in OPS3:
                    op = s[i:i + 2]
                    if op not in OPS2:
                        op = c
                        if op not in OPS1:
                            if c == "!" or c == "?" or c == "$" or c == "`":
                                raise _syntax("invalid syntax", self.line)
                            raise _syntax("invalid character '" + c + "' (U+" +
                                          format(ord(c), "04X") + ")", self.line)
                if op == "(" or op == "[" or op == "{":
                    depth = depth + 1
                    self.put("o", op)
                elif op == ")" or op == "]" or op == "}":
                    depth = depth - 1
                    if depth < 0:
                        raise _syntax("unmatched '" + op + "'", self.line)
                    self.put("o", op)
                else:
                    self.put("o", op)
                i = i + len(op)
        if depth > 0:
            opens: list = []
            for t in self.out:
                if t.kind == "o":
                    if t.text in "([{":
                        opens.append(t)
                    elif t.text in ")]}":
                        opens.pop()
            if opens:
                self.open = opens[-1]
        if self.out and self.out[-1].kind != "nl" and not inline:
            self.put("nl", "")
        while len(indents) > 1:
            indents.pop()
            self.put("de", "")
        self.put("end", "")
        return self.out

    def number(self, i: int) -> int:
        s = self.src
        n = len(s)
        j = i
        base = 10
        if s[i] == "0" and i + 1 < n and s[i + 1] in "xXoObB":
            base = 16 if s[i + 1] in "xX" else 8 if s[i + 1] in "oO" else 2
            j = i + 2
            while j < n and (s[j].isalnum() or s[j] == "_"):
                j = j + 1
            try:
                v: Any = int(s[i:j], 0)
            except ValueError:
                kind = "hexadecimal" if base == 16 else "octal" if base == 8 else "binary"
                raise _syntax("invalid " + kind + " literal", self.line)
            self.put("#", s[i:j], v)
            return j
        real = False
        while j < n and (s[j].isdigit() or s[j] == "_"):
            j = j + 1
        if j < n and s[j] == ".":
            real = True
            j = j + 1
            while j < n and (s[j].isdigit() or s[j] == "_"):
                j = j + 1
        if j < n and s[j] in "eE":
            k = j + 1
            if k < n and s[k] in "+-":
                k = k + 1
            if k < n and s[k].isdigit():
                real = True
                j = k
                while j < n and (s[j].isdigit() or s[j] == "_"):
                    j = j + 1
        text = s[i:j]
        try:
            if j < n and s[j] in "jJ":
                self.put("#", text, complex(0, float(text)))
                return j + 1
            if real:
                self.put("#", text, float(text))
            else:
                if len(text) > 1 and text[0] == "0" and text.strip("0_"):
                    raise _syntax("leading zeros in decimal integer literals are not permitted; use"
                                  " an 0o prefix for octal integers", self.line)
                self.put("#", text, int(text))
        except ValueError:
            raise _syntax("invalid decimal literal", self.line)
        if j < n and (s[j] == "_" or s[j].isalpha()):
            word = j
            while word < n and s[word].isalnum():
                word = word + 1
            if s[j:word] not in KEYWORDS:
                raise _syntax("invalid decimal literal", self.line)
        return j

    def text(self, i: int, prefix: str) -> int:
        # i is at the opening quote
        s = self.src
        n = len(s)
        q = s[i]
        start = self.line
        end = q
        if s[i:i + 3] == q + q + q:
            end = q + q + q
        i = i + len(end)
        j = i
        while True:
            if j >= n or (len(end) == 1 and s[j] == "\n"):
                if len(end) == 3:
                    raise _syntax("unterminated triple-quoted string literal (detected at line " +
                                  str(self.line) + ")", start)
                raise _syntax("unterminated string literal (detected at line " + str(start) + ")",
                              start)
            if s[j] == "\\":
                if j + 1 < n and s[j + 1] == "\n":
                    self.line = self.line + 1
                j = j + 2
                continue
            if s[j] == "\n":
                self.line = self.line + 1
            if s.startswith(end, j):
                break
            if "f" in prefix and s[j] == "{":
                if j + 1 < n and s[j + 1] == "{":
                    j = j + 2
                    continue
                j = self.field_end(j + 1)
                continue
            j = j + 1
        body = s[i:j]
        raw = "r" in prefix
        if "f" in prefix:
            self.out.append(XToken("f", "r" if raw else "", body, start))
        elif "b" in prefix:
            if not body.isascii():
                raise _syntax("bytes can only contain ASCII literal characters", start)
            if not raw:
                body = _unescape(body, True, start)
            self.out.append(XToken("s", "b", body.encode("latin-1"), start))
        else:
            if not raw:
                body = _unescape(body, False, start)
            self.out.append(XToken("s", "", body, start))
        return j + len(end)

    def field_end(self, j: int) -> int:
        # behind the '}' that closes the field j is in
        s = self.src
        n = len(s)
        depth = 1
        while j < n:
            c = s[j]
            if c == "'" or c == '"':
                end = c
                if s[j:j + 3] == c + c + c:
                    end = c + c + c
                k = s.find(end, j + len(end))
                if k < 0:
                    break
                j = k + len(end)
                continue
            if c in "([{":
                depth = depth + 1
            elif c in ")]}":
                depth = depth - 1
                if depth == 0:
                    return j + 1
            j = j + 1
        raise _syntax("f-string: expecting '}'", self.line)


# -- the parser ------------------------------------------------------------


COMPARE = ("==", "!=", "<", ">", "<=", ">=")
AUGMENT = ("+=", "-=", "*=", "/=", "//=", "%=", "**=", "&=", "|=", "^=", ">>=", "<<=", "@=")
LEVELS = (("|",), ("^",), ("&",), ("<<", ">>"), ("+", "-"), ("*", "/", "//", "%", "@"))


class XParser:
    def __init__(self, lexer: XLexer, inline: bool, scope: Any, names: list):
        tokens: list = lexer.run(inline)
        self.open: Any = lexer.open
        self.t: list = tokens
        self.at: int = 0
        self.tok: XToken = tokens[0]
        self.scope: Any = scope
        self.names: list = names    # every XName, to settle once all is read
        self.loops: int = 0
        self.saw_yield: bool = False
        self.shows: bool = False    # an expression statement prints its value

    def step(self):
        self.at = self.at + 1
        self.tok = self.t[self.at]

    def peek(self, k: int) -> XToken:
        if self.at + k < len(self.t):
            return self.t[self.at + k]
        return self.t[-1]

    def is_op(self, text: str) -> bool:
        return self.tok.kind == "o" and self.tok.text == text

    def is_kw(self, text: str) -> bool:
        return self.tok.kind == "k" and self.tok.text == text

    def take_op(self, text: str) -> bool:
        if self.tok.kind == "o" and self.tok.text == text:
            self.step()
            return True
        return False

    def take_kw(self, text: str) -> bool:
        if self.tok.kind == "k" and self.tok.text == text:
            self.step()
            return True
        return False

    def fail(self, text: str = "invalid syntax") -> Any:
        if self.open is not None and self.tok.kind in ("nl", "de", "end"):
            return _syntax("'" + self.open.text + "' was never closed", self.open.line)
        return _syntax(text, self.tok.line)

    def need_op(self, text: str):
        if not self.take_op(text):
            if text == ":":
                raise self.fail("expected ':'")
            raise self.fail()

    def need_name(self) -> str:
        if self.tok.kind != "n":
            raise self.fail()
        name = self.tok.text
        self.step()
        return name

    def name_node(self, name: str) -> Any:
        node = XName(name, self.scope)
        self.names.append(node)
        return node

    def target_name(self, name: str) -> Any:
        self.scope.bind(name)
        return self.name_node(name)

    # expressions

    def expr_list(self) -> Any:
        # `a, b, *c`: a tuple when there is a comma
        first = self.star_expr()
        if not self.is_op(","):
            if isinstance(first, XStar):
                raise self.fail("can't use starred expression here")
            return first
        items = [first]
        while self.take_op(","):
            if self.ends_list():
                break
            items.append(self.star_expr())
        return XSeq("(", items)

    def ends_list(self) -> bool:
        t = self.tok
        if t.kind == "o":
            return t.text in (")", "]", "}", "=", ":", ";") or t.text in AUGMENT
        return t.kind in ("nl", "end", "de") or (t.kind == "k" and t.text in ("in", "for", "if"))

    def star_expr(self) -> Any:
        if self.take_op("*"):
            return XStar(self.binary(0), False)
        return self.named()

    def named(self) -> Any:
        if self.tok.kind == "n" and self.peek(1).kind == "o" and self.peek(1).text == ":=":
            name = self.tok.text
            self.step()
            self.step()
            s: Any = self.scope
            while s.kind == "def" and s.name == "<comp>":
                s.nonlocals[name] = 1
                s = s.up
            s.bind(name)
            node: Any = self.name_node(name)
            if s is not self.scope and s.kind == "module":
                self.scope.nonlocals.pop(name)
                self.scope.globals[name] = 1
            return XWalrus(node, self.expr())
        return self.expr()

    def expr(self) -> Any:
        if self.is_kw("lambda"):
            return self.lambda_()
        if self.is_kw("yield"):
            raise self.fail("exec: a yield inside a larger expression is not supported")
        a = self.or_()
        if self.is_kw("if"):
            self.step()
            c = self.or_()
            if not self.take_kw("else"):
                raise self.fail("expected 'else' after 'if' expression")
            return XIfElse(c, a, self.expr())
        return a

    def or_(self) -> Any:
        a = self.and_()
        if not self.is_kw("or"):
            return a
        items = [a]
        while self.take_kw("or"):
            items.append(self.and_())
        return XBool(True, items)

    def and_(self) -> Any:
        a = self.not_()
        if not self.is_kw("and"):
            return a
        items = [a]
        while self.take_kw("and"):
            items.append(self.not_())
        return XBool(False, items)

    def not_(self) -> Any:
        if self.take_kw("not"):
            return XNot(self.not_())
        return self.compare()

    def compare(self) -> Any:
        a = self.binary(0)
        ops: list = []
        items: list = []
        while True:
            op = ""
            t = self.tok
            if t.kind == "o" and t.text in COMPARE:
                op = t.text
                self.step()
            elif t.kind == "k" and t.text == "in":
                op = "in"
                self.step()
            elif t.kind == "k" and t.text == "not" and self.peek(1).text == "in":
                op = "not in"
                self.step()
                self.step()
            elif t.kind == "k" and t.text == "is":
                self.step()
                op = "is"
                if self.take_kw("not"):
                    op = "is not"
            else:
                break
            ops.append(op)
            items.append(self.binary(0))
        if not ops:
            return a
        return XCompare(a, ops, items)

    def binary(self, level: int) -> Any:
        if level == len(LEVELS):
            return self.unary()
        a = self.binary(level + 1)
        while self.tok.kind == "o" and self.tok.text in LEVELS[level]:
            op = self.tok.text
            self.step()
            b = self.binary(level + 1)
            if op == "+":
                a = XAdd(a, b)
            elif op == "-":
                a = XSub(a, b)
            elif op == "*":
                a = XMul(a, b)
            elif op == "&":
                a = XAnd(a, b)
            elif op == "%":
                a = XMod(a, b)
            elif op == "//":
                a = XFloor(a, b)
            elif op == "/":
                a = XDiv(a, b)
            else:
                a = XOp(op, a, b)
        return a

    def unary(self) -> Any:
        t = self.tok
        if t.kind == "o" and (t.text == "-" or t.text == "+" or t.text == "~"):
            self.step()
            a = self.unary()
            if isinstance(a, XConst) and t.text == "-":
                return XConst(-a.v)
            return XNeg(t.text, a)
        a = self.postfix()
        if self.take_op("**"):
            return XOp("**", a, self.unary())
        return a

    def postfix(self) -> Any:
        a = self.atom()
        while self.tok.kind == "o":
            t = self.tok.text
            if t == ".":
                self.step()
                a = XAttr(a, self.need_name())
            elif t == "(":
                a = self.call(a)
            elif t == "[":
                self.step()
                a = XItem(a, self.subscript())
                self.need_op("]")
            else:
                break
        return a

    def subscript(self) -> Any:
        first = self.one_subscript()
        if not self.is_op(","):
            if isinstance(first, XStar):
                return XSeq("(", [first])
            return first
        items = [first]
        while self.take_op(","):
            if self.is_op("]"):
                break
            items.append(self.one_subscript())
        return XSeq("(", items)

    def one_subscript(self) -> Any:
        a: Any = None
        if not self.is_op(":"):
            a = self.star_expr()
            if not self.is_op(":"):
                return a
        self.step()
        b: Any = None
        c: Any = None
        if not self.is_op(":") and not self.is_op("]") and not self.is_op(","):
            b = self.expr()
        if self.take_op(":"):
            if not self.is_op("]") and not self.is_op(","):
                c = self.expr()
        return XSlice(a, b, c)

    def call(self, fn: Any) -> Any:
        args: list = []
        names: list = []
        vals: list = []
        self.call_args(args, names, vals)
        if isinstance(fn, XName) and fn.name == "super" and not args and not names:
            return XSuper()
        return XCall(fn, args, names, vals)

    def call_args(self, args: list, names: list, vals: list):
        self.step()
        while not self.is_op(")"):
            if self.take_op("**"):
                names.append(None)
                vals.append(self.expr())
            elif self.take_op("*"):
                args.append(XStar(self.expr(), False))
            elif self.tok.kind == "n" and self.peek(1).kind == "o" and self.peek(1).text == "=":
                name = self.tok.text
                if name in names:
                    raise self.fail("keyword argument repeated: " + name)
                self.step()
                self.step()
                names.append(name)
                vals.append(self.expr())
            else:
                if names:
                    if None in names:
                        raise self.fail("positional argument follows keyword argument unpacking")
                    raise self.fail("positional argument follows keyword argument")
                mark = self.at
                a: Any = self.named()
                if self.is_kw("for"):
                    self.rewind(mark)
                    a = self.comprehension("(", False)
                args.append(a)
            if not self.take_op(","):
                break
        if not self.take_op(")"):
            raise self.fail("invalid syntax. Perhaps you forgot a comma?"
                            if self.tok.kind in ("n", "#", "s", "f") else "invalid syntax")

    def rewind(self, mark: int):
        # read again, in another scope: forget the names met since
        while self.names and self.names[-1].scope is self.scope and self.at > mark and \
                self.names[-1].name in self.span(mark):
            self.names.pop()
        self.at = mark
        self.tok = self.t[mark]

    def span(self, mark: int) -> dict:
        found = {}
        for i in range(mark, self.at):
            if self.t[i].kind == "n":
                found[self.t[i].text] = 1
        return found

    def comprehension(self, kind: str, keyed: bool) -> Any:
        # at the element; reads up to the closing bracket
        outer: Any = self.scope
        inner = XScope("def", outer)
        inner.name = "<comp>"
        self.scope = inner
        key: Any = None
        elt: Any = None
        if keyed:
            key = self.expr()
            self.need_op(":")
            elt = self.expr()
        else:
            elt = self.named()
        loops: list = []
        while self.take_kw("for"):
            target = self.target_list()
            if not self.take_kw("in"):
                raise self.fail()
            if not loops:
                self.scope = outer
            it: Any = self.or_()
            if self.is_kw("if") and self.else_ahead():
                self.step()
                c: Any = self.or_()
                self.step()
                it = XIfElse(c, it, self.expr())
            self.scope = inner
            conds: list = []
            while self.take_kw("if"):
                conds.append(self.cond_())
            loops.append((target, it, conds))
        self.scope = outer
        return XComp(kind, key, elt, loops)

    def cond_(self) -> Any:
        if self.tok.kind == "n" and self.peek(1).text == ":=":
            return self.named()
        if self.is_kw("lambda"):
            return self.lambda_()
        return self.or_()

    def else_ahead(self) -> bool:
        depth = 0
        i = self.at + 1
        while i < len(self.t):
            t: XToken = self.t[i]
            if t.kind == "o" and t.text in "([{":
                depth = depth + 1
            elif t.kind == "o" and t.text in ")]}":
                depth = depth - 1
                if depth < 0:
                    return False
            elif depth == 0 and t.kind == "k":
                if t.text == "else":
                    return True
                if t.text == "for" or t.text == "if":
                    return False
            elif t.kind == "end":
                return False
            i = i + 1
        return False

    def atom(self) -> Any:
        t = self.tok
        k = t.kind
        if k == "n":
            self.step()
            return self.name_node(t.text)
        if k == "#":
            self.step()
            return XConst(t.value)
        if k == "s" or k == "f":
            return self.strings()
        if k == "k":
            if t.text == "None":
                self.step()
                return XConst(None)
            if t.text == "True":
                self.step()
                return XConst(True)
            if t.text == "False":
                self.step()
                return XConst(False)
            if t.text == "lambda":
                return self.lambda_()
            raise self.fail()
        if k == "o":
            if t.text == "(":
                return self.paren()
            if t.text == "[":
                self.step()
                return self.display("[", "]")
            if t.text == "{":
                self.step()
                return self.braces()
            if t.text == "...":
                self.step()
                return XConst(...)
        raise self.fail()

    def paren(self) -> Any:
        self.step()
        if self.take_op(")"):
            return XSeq("(", [])
        mark = self.at
        first = self.star_expr()
        if self.is_kw("for"):
            self.rewind(mark)
            c = self.comprehension("(", False)
            self.need_op(")")
            return c
        if self.take_op(")"):
            if isinstance(first, XStar):
                raise self.fail("cannot use starred expression here")
            return first
        items = [first]
        while self.take_op(","):
            if self.is_op(")"):
                break
            items.append(self.star_expr())
        if not self.take_op(")"):
            raise self.fail("invalid syntax. Perhaps you forgot a comma?")
        return XSeq("(", items)

    def display(self, kind: str, close: str) -> Any:
        if self.take_op(close):
            return XSeq(kind, [])
        mark = self.at
        first = self.star_expr()
        if self.is_kw("for"):
            self.rewind(mark)
            c = self.comprehension(kind, False)
            self.need_op(close)
            return c
        items = [first]
        while self.take_op(","):
            if self.is_op(close):
                break
            items.append(self.star_expr())
        if not self.take_op(close):
            raise self.fail("invalid syntax. Perhaps you forgot a comma?")
        return XSeq(kind, items)

    def braces(self) -> Any:
        if self.take_op("}"):
            return XDict([], [])
        keys: list = []
        vals: list = []
        mark = self.at
        if not self.is_op("**"):
            first = self.star_expr()
            if not self.is_op(":"):
                self.rewind(mark)
                return self.display("{", "}")
            self.step()
            v = self.expr()
            if self.is_kw("for"):
                self.rewind(mark)
                c = self.comprehension(":", True)
                self.need_op("}")
                return c
            keys.append(first)
            vals.append(v)
            if not self.take_op(","):
                self.need_op("}")
                return XDict(keys, vals)
        while not self.is_op("}"):
            if self.take_op("**"):
                keys.append(None)
                vals.append(self.binary(0))
            else:
                keys.append(self.expr())
                self.need_op(":")
                vals.append(self.expr())
            if not self.take_op(","):
                break
        self.need_op("}")
        return XDict(keys, vals)

    def strings(self) -> Any:
        parts: list = []
        text = ""
        data: Any = None
        line = self.tok.line
        while self.tok.kind == "s" or self.tok.kind == "f":
            t = self.tok
            if t.kind == "f":
                if text:
                    parts.append(XConst(text))
                    text = ""
                self.fstring(t.value, t.text == "r", parts, t.line)
                if not parts:
                    parts.append(XConst(""))
            elif t.text == "b":
                data = t.value if data is None else data + t.value
            else:
                text = text + t.value
                if data is not None:
                    raise _syntax("cannot mix bytes and nonbytes literals", line)
            self.step()
        if data is not None:
            if text or parts:
                raise _syntax("cannot mix bytes and nonbytes literals", line)
            return XConst(data)
        if not parts:
            return XConst(text)
        if text:
            parts.append(XConst(text))
        return XFormat(parts)

    def fstring(self, s: str, raw: bool, parts: list, line: int):
        i = 0
        n = len(s)
        text: list = []
        while i < n:
            c = s[i]
            if c == "{" and i + 1 < n and s[i + 1] == "{":
                text.append("{")
                i = i + 2
            elif c == "}":
                if i + 1 < n and s[i + 1] == "}":
                    text.append("}")
                    i = i + 2
                else:
                    raise _syntax("f-string: single '}' is not allowed", line)
            elif c == "{":
                self.flush(text, raw, parts, line)
                text = []
                i = self.field(s, i + 1, raw, parts, line)
            elif c == "\\" and not raw and i + 1 < n:
                if s[i + 1] == "{" or s[i + 1] == "}":
                    text.append("\\")
                    i = i + 1
                else:
                    text.append(s[i:i + 2])
                    i = i + 2
            else:
                text.append(c)
                i = i + 1
        self.flush(text, raw, parts, line)

    def flush(self, text: list, raw: bool, parts: list, line: int):
        if text:
            s = "".join(text)
            if not raw:
                s = _unescape(s, False, line)
            parts.append(XConst(s))

    def field(self, s: str, i: int, raw: bool, parts: list, line: int) -> int:
        # i is behind the '{'; answers where the text goes on
        n = len(s)
        j = i
        depth = 0
        while j < n:
            c = s[j]
            if c == "'" or c == '"':
                end = c
                if s[j:j + 3] == c + c + c:
                    end = c + c + c
                j = s.find(end, j + len(end)) + len(end)
                continue
            if c in "([{":
                depth = depth + 1
            elif c in ")]}" and depth > 0:
                depth = depth - 1
            elif depth == 0:
                if c == "}" or c == ":":
                    break
                if c == "!" and s[j + 1:j + 2] != "=":
                    break
                if c == "=" and s[j + 1:j + 2] != "=" and s[j - 1:j] not in ("=", "!", "<", ">"):
                    if s[j + 1:].lstrip()[:1] in ("}", "!", ":"):
                        break
                elif c == "=" and s[j + 1:j + 2] == "=":
                    j = j + 1
            j = j + 1
        code = s[i:j]
        if not code.strip():
            raise _syntax("f-string: valid expression required before '}'", line)
        node: Any = self.sub_expr(code, line)
        conv = ""
        spec: Any = None
        if s[j] == "=":
            k = j + 1
            while s[k] == " ":
                k = k + 1
            parts.append(XConst(s[i:k]))
            j = k
            if s[j] == "}":
                conv = "r"
        if s[j] == "!":
            conv = s[j + 1]
            if conv not in "rsa":
                raise _syntax("f-string: invalid conversion character '" + conv +
                              "': expected 's', 'r', or 'a'", line)
            j = j + 2
        if s[j] == ":":
            j = j + 1
            k = j
            depth = 0
            while k < n:
                if s[k] == "{":
                    depth = depth + 1
                elif s[k] == "}":
                    if depth == 0:
                        break
                    depth = depth - 1
                k = k + 1
            inner: list = []
            self.fstring(s[j:k], raw, inner, line)
            spec = XFormat(inner)
            j = k
        if s[j:j + 1] != "}":
            raise _syntax("f-string: expecting '}'", line)
        parts.append(XField(node, conv, spec))
        return j + 1

    def sub_expr(self, code: str, line: int) -> Any:
        p = XParser(XLexer(code, line), True, self.scope, self.names)
        node: Any = p.expr_list()
        if p.tok.kind != "end":
            raise _syntax("f-string: invalid syntax", line)
        return node

    # parameters

    def params(self, code: Any, close: str, notes: bool):
        s: Any = code
        outer: Any = self.scope.up
        inner: Any = self.scope
        seen_star = False
        while not self.is_op(close):
            if self.take_op("/"):
                s.posonly = len(s.names)
            elif self.take_op("**"):
                s.starstar = self.need_name()
                inner.bind(s.starstar)
                self.note(notes, outer, inner)
            elif self.take_op("*"):
                seen_star = True
                if self.tok.kind == "n":
                    s.star = self.need_name()
                    inner.bind(s.star)
                    self.note(notes, outer, inner)
            else:
                name = self.need_name()
                if name in inner.bound:
                    raise self.fail("duplicate argument '" + name + "' in function definition")
                inner.bind(name)
                self.note(notes, outer, inner)
                dflt: Any = None
                if self.take_op("="):
                    self.scope = outer
                    dflt = self.expr()
                    self.scope = inner
                if seen_star:
                    s.kwonly.append(name)
                    s.kwdefaults.append(dflt)
                else:
                    s.names.append(name)
                    if dflt is not None:
                        s.defaults.append(dflt)
                    elif s.defaults:
                        raise self.fail("parameter without a default follows parameter with a default")
            if not self.take_op(","):
                break
        self.need_op(close)

    def note(self, notes: bool, outer: Any, inner: Any):
        if notes and self.take_op(":"):
            self.scope = outer
            self.star_expr()
            self.scope = inner

    def qual(self, name: str) -> str:
        parts = [name]
        s: Any = self.scope
        while s is not None:
            if s.kind == "class":
                parts.append(s.name)
            elif s.kind == "def" and s.name != "<comp>":
                parts.append(s.name + ".<locals>")
            s = s.up
        return ".".join(reversed(parts))

    def lambda_(self) -> Any:
        self.step()
        code = XCode("<lambda>", self.qual("<lambda>"))
        outer: Any = self.scope
        self.scope = XScope("def", outer)
        self.scope.name = "<lambda>"
        self.params(code, ":", False)
        code.expr = self.expr()
        self.scope = outer
        return XLambda(code)

    # targets

    def target_list(self) -> Any:
        first = self.one_target()
        if not self.is_op(","):
            return first
        items = [first]
        while self.take_op(","):
            if self.ends_list():
                break
            items.append(self.one_target())
        return XSeq("(", items)

    def one_target(self) -> Any:
        if self.take_op("*"):
            return XStar(self.as_target(self.postfix()), False)
        return self.as_target(self.postfix())

    def as_target(self, node: Any) -> Any:
        if isinstance(node, XName):
            self.scope.bind(node.name)
            return node
        if isinstance(node, XAttr) or isinstance(node, XItem):
            return node
        if isinstance(node, XSeq) and node.kind != "{":
            for it in node.items:
                self.as_target(it)
            return node
        if isinstance(node, XStar):
            self.as_target(node.a)
            return node
        what = "expression"
        if isinstance(node, XConst):
            what = "literal"
            if node.v is None or node.v is True or node.v is False:
                what = repr(node.v)
            elif node.v is ...:
                what = "ellipsis"
        elif isinstance(node, XCall):
            what = "function call"
        elif isinstance(node, XCompare):
            what = "comparison"
        elif isinstance(node, XLambda):
            what = "lambda"
        elif isinstance(node, XIfElse):
            what = "conditional expression"
        elif isinstance(node, XDict):
            what = "dict literal"
        elif isinstance(node, XSeq):
            what = "set display"
        elif isinstance(node, XFormat):
            what = "f-string expression"
        raise self.fail("cannot assign to " + what +
                        (" here. Maybe you meant '==' instead of '='?"
                         if what not in ("None", "True", "False") and not isinstance(node, XLambda)
                         else ""))

    # statements

    def program(self) -> Any:
        items: list = []
        while self.tok.kind != "end":
            if self.tok.kind == "in":
                raise _indent("unexpected indent", self.tok.line)
            self.statement(items)
        return XBlock(items)

    def suite(self, what: str, line: int) -> Any:
        self.need_op(":")
        items: list = []
        if self.tok.kind != "nl":
            self.simple_line(items)
            return XBlock(items)
        self.step()
        if self.tok.kind != "in":
            raise _indent("expected an indented block after " + what + " on line " + str(line),
                          self.tok.line)
        self.step()
        while self.tok.kind != "de" and self.tok.kind != "end":
            self.statement(items)
        if self.tok.kind == "de":
            self.step()
        return XBlock(items)

    def simple_line(self, items: list):
        while True:
            items.append(self.simple())
            if self.take_op(";"):
                if self.tok.kind == "nl":
                    break
                continue
            break
        if self.tok.kind != "nl":
            if self.tok.kind == "end":
                return
            raise self.fail()
        self.step()

    def yielding(self, block: Any) -> bool:
        for it in block.items:
            if isinstance(it, XYielding):
                return True
        return False

    def statement(self, items: list):
        t = self.tok
        line = t.line
        if t.kind == "nl":
            self.step()
            return
        if t.kind == "k":
            w = t.text
            if w == "if":
                items.append(self.if_())
                return
            if w == "while":
                self.step()
                c = self.named()
                self.loops = self.loops + 1
                a = self.suite("'while' statement", line)
                self.loops = self.loops - 1
                b = self.else_()
                if self.yielding(a) or (b is not None and self.yielding(b)):
                    items.append(XWhileG(c, a, b))
                else:
                    items.append(XWhile(c, a, b))
                return
            if w == "for":
                self.step()
                target = self.target_list()
                if not self.take_kw("in"):
                    raise self.fail()
                it = self.expr_list()
                self.loops = self.loops + 1
                a = self.suite("'for' statement", line)
                self.loops = self.loops - 1
                b = self.else_()
                if self.yielding(a) or (b is not None and self.yielding(b)):
                    items.append(XForG(target, it, a, b))
                else:
                    items.append(XFor(target, it, a, b))
                return
            if w == "def":
                items.append(self.def_([]))
                return
            if w == "class":
                items.append(self.class_([]))
                return
            if w == "try":
                items.append(self.try_())
                return
            if w == "with":
                self.step()
                items.append(self.with_())
                return
            if w == "async" or w == "await":
                raise self.fail("exec: async code is not supported")
        elif t.kind == "o" and t.text == "@":
            wraps: list = []
            while self.take_op("@"):
                wraps.append(self.named())
                if self.tok.kind != "nl":
                    raise self.fail()
                self.step()
            if self.is_kw("def"):
                items.append(self.def_(wraps))
            elif self.is_kw("class"):
                items.append(self.class_(wraps))
            else:
                raise self.fail()
            return
        self.simple_line(items)

    def else_(self) -> Any:
        line = self.tok.line
        if self.take_kw("else"):
            return self.suite("'else' statement", line)
        return None

    def if_(self) -> Any:
        line = self.tok.line
        word = "'" + self.tok.text + "' statement"
        self.step()
        c = self.named()
        a = self.suite(word, line)
        b: Any = None
        if self.is_kw("elif"):
            b = XBlock([self.if_()])
        else:
            b = self.else_()
        if self.yielding(a) or (b is not None and self.yielding(b)):
            return XIfG(c, a, b)
        return XIf(c, a, b)

    def def_(self, wraps: list) -> Any:
        line = self.tok.line
        self.step()
        name = self.need_name()
        code = XCode(name, self.qual(name))
        target = self.target_name(name)
        outer: Any = self.scope
        inner = XScope("def", outer)
        inner.name = name
        self.scope = inner
        self.need_op("(")
        self.params(code, ")", True)
        if self.take_op("->"):
            self.scope = outer
            self.expr_list()
            self.scope = inner
        loops = self.loops
        self.loops = 0
        body = self.suite("function definition", line)
        self.loops = loops
        code.body = body
        code.yields = inner.yields
        code.doc = _doc(body)
        self.scope = outer
        return XDef(code, target, wraps)

    def class_(self, wraps: list) -> Any:
        line = self.tok.line
        self.step()
        name = self.need_name()
        qual = self.qual(name)
        target = self.target_name(name)
        args: list = []
        names: list = []
        vals: list = []
        if self.is_op("("):
            self.call_args(args, names, vals)
        outer: Any = self.scope
        self.scope = XScope("class", outer)
        self.scope.name = name
        body = self.suite("class definition", line)
        self.scope = outer
        return XClassDef(name, args, names, vals, body, target, wraps, _doc(body), qual)

    def try_(self) -> Any:
        line = self.tok.line
        self.step()
        body = self.suite("'try' statement", line)
        arms: list = []
        gen = self.yielding(body)
        while self.is_kw("except"):
            line = self.tok.line
            self.step()
            if self.is_op("*"):
                raise self.fail("exec: except* is not supported")
            what: Any = None
            target: Any = None
            if self.tok.kind == "nl":
                raise self.fail("expected ':'")
            if not self.is_op(":"):
                what = self.expr()
                if self.is_op(","):
                    items = [what]
                    while self.take_op(","):
                        items.append(self.expr())
                    what = XSeq("(", items)
                if self.take_kw("as"):
                    target = self.target_name(self.need_name())
            block = self.suite("'except' statement", line)
            gen = gen or self.yielding(block)
            arms.append((what, target, block))
        other: Any = None
        final: Any = None
        if arms:
            other = self.else_()
        line = self.tok.line
        if self.take_kw("finally"):
            final = self.suite("'finally' statement", line)
        if not arms and final is None:
            raise self.fail("expected 'except' or 'finally' block")
        if gen or (other is not None and self.yielding(other)) or \
                (final is not None and self.yielding(final)):
            return XTryG(body, arms, other, final)
        return XTry(body, arms, other, final)

    def with_(self) -> Any:
        line = self.tok.line
        wrapped = False
        if self.is_op("("):
            # `with (a as b, c as d):` or a parenthesised expression
            depth = 0
            i = self.at
            while i < len(self.t):
                t: XToken = self.t[i]
                if t.kind == "o" and t.text in "([{":
                    depth = depth + 1
                elif t.kind == "o" and t.text in ")]}":
                    depth = depth - 1
                    if depth == 0:
                        break
                elif depth == 1 and t.kind == "k" and t.text == "as":
                    wrapped = True
                i = i + 1
        if wrapped:
            self.step()
        heads: list = []
        while True:
            a = self.expr()
            target: Any = None
            if self.take_kw("as"):
                target = self.one_target()
            heads.append((a, target))
            if not self.take_op(","):
                break
            if wrapped and self.is_op(")"):
                break
        if wrapped:
            self.need_op(")")
        body: Any = self.suite("'with' statement", line)
        for a, target in reversed(heads):
            node: Any = None
            if self.yielding(body):
                node = XWithG(a, target, body)
            else:
                node = XWith(a, target, body)
            body = XBlock([node])
        return body.items[0]

    def yield_(self, targets: list, back: bool) -> Any:
        if self.scope.kind != "def" or self.scope.name == "<comp>":
            raise self.fail("'yield' outside function")
        self.scope.yields = True
        self.step()
        if self.take_kw("from"):
            return XYield(self.expr(), True, targets, back)
        if self.ends_list():
            return XYield(None, False, targets, back)
        return XYield(self.expr_list(), False, targets, back)

    def maybe_yield(self) -> bool:
        # at `yield`, or at `(yield ...)` with nothing around it
        if self.is_kw("yield"):
            return True
        if not (self.is_op("(") and self.peek(1).kind == "k" and self.peek(1).text == "yield"):
            return False
        depth = 0
        i = self.at
        while i < len(self.t):
            t: XToken = self.t[i]
            if t.kind == "o" and t.text in "([{":
                depth = depth + 1
            elif t.kind == "o" and t.text in ")]}":
                depth = depth - 1
                if depth == 0:
                    break
            i = i + 1
        return self.t[i + 1].kind == "nl" or self.t[i + 1].text == ";"

    def yield_part(self, targets: list, back: bool) -> Any:
        if self.take_op("("):
            y = self.yield_(targets, back)
            self.need_op(")")
            return y
        return self.yield_(targets, back)

    def simple(self) -> Any:
        t = self.tok
        if t.kind == "k":
            w = t.text
            if w == "pass":
                self.step()
                return XLeave(NORMAL)
            if w == "break" or w == "continue":
                if self.loops == 0:
                    raise self.fail("'break' outside loop" if w == "break" else
                                    "'continue' not properly in loop")
                self.step()
                return XLeave(BREAK if w == "break" else CONTINUE)
            if w == "return":
                if self.scope.kind != "def":
                    raise self.fail("'return' outside function")
                self.step()
                if self.maybe_yield():
                    return self.yield_part([], True)
                if self.ends_list():
                    return XReturn(None)
                return XReturn(self.expr_list())
            if w == "raise":
                self.step()
                if self.ends_list():
                    return XRaise(None, None)
                a = self.expr()
                cause: Any = None
                if self.take_kw("from"):
                    cause = self.expr()
                return XRaise(a, cause)
            if w == "global" or w == "nonlocal":
                self.step()
                while True:
                    name = self.need_name()
                    if w == "global":
                        self.scope.globals[name] = 1
                    else:
                        if self.scope.kind == "module":
                            raise self.fail("nonlocal declaration not allowed at module level")
                        self.scope.nonlocals[name] = 1
                    if not self.take_op(","):
                        break
                return XLeave(NORMAL)
            if w == "del":
                self.step()
                targets: list = []
                while True:
                    targets.append(self.as_target(self.postfix()))
                    if not self.take_op(",") or self.ends_list():
                        break
                return XDel(targets)
            if w == "assert":
                self.step()
                a = self.expr()
                b: Any = None
                if self.take_op(","):
                    b = self.expr()
                return XAssert(a, b)
            if w == "import":
                self.step()
                nodes: list = []
                while True:
                    module = self.dotted()
                    imp = XImport(module, [], self.scope)
                    if self.take_kw("as"):
                        imp.target = self.target_name(self.need_name())
                    else:
                        imp.target = None
                        if "." not in module:
                            imp.target = self.target_name(module)
                        else:
                            imp.root = self.target_name(module.split(".")[0])
                    nodes.append(imp)
                    if not self.take_op(","):
                        break
                return XBlock(nodes)
            if w == "from":
                self.step()
                module = self.dotted()
                if not self.take_kw("import"):
                    raise self.fail()
                wrapped = self.take_op("(")
                names: list = []
                while True:
                    if self.is_op("*"):
                        raise self.fail("exec: 'from ... import *' is not supported")
                    name = self.need_name()
                    bound = name
                    if self.take_kw("as"):
                        bound = self.need_name()
                    names.append((name, self.target_name(bound)))
                    if not self.take_op(","):
                        break
                    if wrapped and self.is_op(")"):
                        break
                if wrapped:
                    self.need_op(")")
                return XImport(module, names, self.scope)
        if self.maybe_yield():
            return self.yield_part([], False)
        first = self.expr_or_star()
        t = self.tok
        if t.kind != "o" or t.text == ";":
            if self.shows and self.scope.kind == "module":
                return XShow(first)
            return first
        if t.text == "=":
            targets = [self.as_target(first)]
            value: Any = None
            while self.take_op("="):
                if self.maybe_yield():
                    return self.yield_part(targets, False)
                value = self.expr_or_star()
                if self.is_op("="):
                    targets.append(self.as_target(value))
            return XAssign(targets, value)
        if t.text in AUGMENT:
            if not (isinstance(first, XName) or isinstance(first, XAttr) or isinstance(first, XItem)):
                what = "expression"
                if isinstance(first, XSeq):
                    what = {"(": "tuple", "[": "list", "{": "set display"}[first.kind]
                elif isinstance(first, XConst):
                    what = "literal"
                elif isinstance(first, XCall):
                    what = "function call"
                raise self.fail("'" + what + "' is an illegal expression for augmented assignment")
            self.as_target(first)
            self.step()
            return XBump(t.text[:-1], first, self.expr_list())
        if t.text == ":":
            self.step()
            self.as_target(first)
            note = self.expr()
            v: Any = None
            if self.take_op("="):
                v = self.expr_list()
            return XAnnotated(first, note, v, self.scope)
        return first

    def expr_or_star(self) -> Any:
        if self.is_op("*"):
            node = self.expr_list_loose()
            return node
        return self.expr_list()

    def expr_list_loose(self) -> Any:
        items = [self.star_expr()]
        if not self.is_op(","):
            raise self.fail("can't use starred expression here")
        while self.take_op(","):
            if self.ends_list():
                break
            items.append(self.star_expr())
        return XSeq("(", items)

    def dotted(self) -> str:
        name = self.need_name()
        while self.take_op("."):
            name = name + "." + self.need_name()
        return name


def _doc(body: Any) -> Any:
    if body.items and isinstance(body.items[0], XConst) and type(body.items[0].v) is str:
        return body.items[0].v
    return None


# -- entry points ----------------------------------------------------------


class XProgram:
    """What compile() answers."""

    def __init__(self, tree: Any, mode: str, filename: str):
        self.tree: Any = tree
        self.mode: str = mode
        self.co_filename = filename
        self.co_name = "<module>"

    def __repr__(self) -> str:
        return "<code object <module> at " + hex(id(self)) + ", file \"" + self.co_filename + \
            "\", line 1>"

    def replace(self, **kw: Any) -> Any:
        c = XProgram(self.tree, self.mode, self.co_filename)
        c.co_name = self.co_name
        for k in kw:
            setattr(c, k, kw[k])
        return c


CACHE: dict = {}


def _parse(src: Any, mode: str) -> Any:
    if type(src) is not str:
        if type(src) is bytes or type(src) is bytearray:
            src = src.decode("utf-8")
        else:
            raise TypeError(mode + "() arg 1 must be a string, bytes or code object")
    key = mode + src
    if key in CACHE:
        return CACHE[key]
    names: list = []
    text = src
    if mode == "eval":
        text = src.strip(" \t\n\r")
    if "\r" in text:
        text = text.replace("\r\n", "\n").replace("\r", "\n")
    scope = XScope("module", None)
    p = XParser(XLexer(text, 1), False, scope, names)
    tree: Any = None
    if mode == "eval":
        if p.tok.kind == "end":
            raise p.fail()
        tree = p.expr_list()
        while p.tok.kind == "nl":
            p.step()
        if p.tok.kind != "end":
            raise p.fail()
    else:
        tree = p.program()
    for node in names:
        node.settle()
    if len(CACHE) > 500:
        CACHE.clear()
    CACHE[key] = tree
    return tree


def _more(p: Any, e: Any) -> bool:
    """Whether the parse stopped because the source did."""
    return p.tok.kind == "end" or p.tok.kind == "de" or \
        (e.msg is not None and e.msg.endswith("was never closed"))


def run_command(src: str, filename: str, partial: bool) -> Any:
    """One statement typed at a prompt. partial: None for the start of one."""
    if partial and src.endswith("\\") or src.endswith("\\\n"):
        return None
    names: list = []
    try:
        lx = XLexer(src, 1)
        p = XParser(lx, False, XScope("module", None), names)
    except SyntaxError as e:
        if partial and (e.msg.startswith("unterminated triple") or
                        e.msg.endswith("was never closed")):
            return None
        e.filename = filename
        raise
    p.shows = True
    items: list = []
    block = False
    try:
        while p.tok.kind == "nl":
            p.step()
        if p.tok.kind == "in":
            raise _indent("unexpected indent", p.tok.line)
        if p.tok.kind != "end":
            block = p.tok.kind == "k" and p.tok.text in COMPOUND or p.is_op("@")
            p.statement(items)
        while p.tok.kind == "nl":
            p.step()
        if p.tok.kind != "end":
            raise _syntax("invalid syntax" if block else
                          "multiple statements found while compiling a single statement",
                          p.tok.line)
        if block and partial and not src.endswith("\n"):
            return None
        for node in names:
            node.settle()
    except SyntaxError as e:
        if partial and _more(p, e):
            return None
        e.filename = filename
        raise
    return XProgram(XBlock(items), "single", filename)


COMPOUND = {"if", "while", "for", "try", "with", "def", "class", "async"}


def _space(g: Any, l: Any, what: str) -> Any:
    if g is None:
        g = {}
    if not isinstance(g, dict):
        raise TypeError(what + "() globals must be a dict, not " + _type_name(g))
    if "__builtins__" not in g:
        g["__builtins__"] = BUILTINS
    lm: Any = None
    if l is None:
        l = g
    if type(l) is not dict:
        # a mapping of the caller's: asked for each name, KeyError being "not here"
        if not isinstance(l, dict) and not hasattr(l, "__getitem__"):
            raise TypeError("locals must be a mapping" if what == "eval" else
                            "exec() locals must be a mapping or None, not " + _type_name(l))
        lm = l
        if not isinstance(l, dict):
            l = {}
    fr = XFrame(g, l, None)
    fr.lm = lm
    if type(g) is not dict:
        fr.gm = g
    return fr


def run_exec(src: Any, g: Any = None, l: Any = None):
    tree: Any = None
    if isinstance(src, XProgram):
        tree = src.tree
    else:
        tree = _parse(src, "exec")
    fr = _space(g, l, "exec")
    if isinstance(src, XProgram) and src.mode == "eval":
        tree.ev(fr)
    else:
        tree.ex(fr)


def run_eval(src: Any, g: Any = None, l: Any = None) -> Any:
    fr = _space(g, l, "eval")
    if isinstance(src, XProgram):
        if src.mode != "eval":
            src.tree.ex(fr)
            return None
        return src.tree.ev(fr)
    tree: Any = _parse(src, "eval")
    return tree.ev(fr)


def run_compile(src: Any, filename: Any, mode: Any, flags: Any = 0, dont_inherit: Any = False,
                optimize: Any = -1) -> Any:
    if mode not in ("exec", "eval", "single"):
        raise ValueError("compile() mode must be 'exec', 'eval' or 'single'")
    if type(src) not in (str, bytes) and hasattr(src, "_pxx_source"):
        tree: Any = src                 # a tree of module ast
        src = tree._pxx_source()
    if mode == "single":
        return run_command(src, str(filename), False)
    try:
        return XProgram(_parse(src, "eval" if mode == "eval" else "exec"), mode, str(filename))
    except SyntaxError as e:
        e.filename = str(filename)
        raise
