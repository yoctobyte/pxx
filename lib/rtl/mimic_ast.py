# SPDX-License-Identifier: 0BSD
"""ast: Python source as a tree of nodes, and back.

The node classes and their fields are those of the grammar in the documentation
of the module. `literal_eval` alone does not bring this in (lib/rtl/ast.pas)."""
from typing import Any

PyCF_ALLOW_TOP_LEVEL_AWAIT = 8192
PyCF_ONLY_AST = 1024
PyCF_OPTIMIZED_AST = 33792
PyCF_TYPE_COMMENTS = 4096


def _rest(node: Any, kw: Any) -> None:
    for k in kw:
        setattr(node, k, kw[k])


class AST:
    _fields = ()
    _attributes = ()
    _optional = ()

    def __repr__(self) -> str:
        return _show(self, 3)

    def _pxx_source(self) -> str:       # for compile()
        return unparse(self)


def _show(v: Any, depth: int) -> str:
    if isinstance(v, AST):
        name = type(v).__name__
        if depth <= 0:
            return name + "(...)"
        if not v._fields:
            return name + "()"
        return name + "(" + ", ".join([f + "=" + _show(getattr(v, f, None), depth - 1) for f in v._fields]) + ")"
    if isinstance(v, list):
        if len(v) > 2:
            return "[" + _show(v[0], depth) + ", ..., " + _show(v[-1], depth) + "]"
        return "[" + ", ".join([_show(x, depth) for x in v]) + "]"
    return repr(v)


class mod(AST):
    pass


class Expression(mod):
    _fields = ("body",)
    def __init__(self, body: Any = None, **kw: Any):
        self.body: Any = body
        if kw: _rest(self, kw)


class FunctionType(mod):
    _fields = ("argtypes", "returns",)
    def __init__(self, argtypes: Any = None, returns: Any = None, **kw: Any):
        self.argtypes: Any = [] if argtypes is None else argtypes
        self.returns: Any = returns
        if kw: _rest(self, kw)


class Interactive(mod):
    _fields = ("body",)
    def __init__(self, body: Any = None, **kw: Any):
        self.body: Any = [] if body is None else body
        if kw: _rest(self, kw)


class Module(mod):
    _fields = ("body", "type_ignores",)
    def __init__(self, body: Any = None, type_ignores: Any = None, **kw: Any):
        self.body: Any = [] if body is None else body
        self.type_ignores: Any = [] if type_ignores is None else type_ignores
        if kw: _rest(self, kw)


class expr_context(AST):
    pass


class Del(expr_context):
    pass


class Load(expr_context):
    pass


class Store(expr_context):
    pass


_LOAD = Load()
_STORE = Store()
_DEL = Del()


class boolop(AST):
    pass


class And(boolop):
    pass


class Or(boolop):
    pass


class operator(AST):
    pass


class Add(operator):
    pass


class BitAnd(operator):
    pass


class BitOr(operator):
    pass


class BitXor(operator):
    pass


class Div(operator):
    pass


class FloorDiv(operator):
    pass


class LShift(operator):
    pass


class MatMult(operator):
    pass


class Mod(operator):
    pass


class Mult(operator):
    pass


class Pow(operator):
    pass


class RShift(operator):
    pass


class Sub(operator):
    pass


class unaryop(AST):
    pass


class Invert(unaryop):
    pass


class Not(unaryop):
    pass


class UAdd(unaryop):
    pass


class USub(unaryop):
    pass


class cmpop(AST):
    pass


class Eq(cmpop):
    pass


class Gt(cmpop):
    pass


class GtE(cmpop):
    pass


class In(cmpop):
    pass


class Is(cmpop):
    pass


class IsNot(cmpop):
    pass


class Lt(cmpop):
    pass


class LtE(cmpop):
    pass


class NotEq(cmpop):
    pass


class NotIn(cmpop):
    pass


class comprehension(AST):
    _fields = ("target", "iter", "ifs", "is_async",)
    def __init__(self, target: Any = None, iter: Any = None, ifs: Any = None, is_async: Any = None, **kw: Any):
        self.target: Any = target
        self.iter: Any = iter
        self.ifs: Any = [] if ifs is None else ifs
        self.is_async: Any = is_async
        if kw: _rest(self, kw)


class excepthandler(AST):
    _attributes = ("lineno", "col_offset", "end_lineno", "end_col_offset")
    lineno: Any
    col_offset: Any
    end_lineno: Any
    end_col_offset: Any


class ExceptHandler(excepthandler):
    _fields = ("type", "name", "body",)
    _optional = ("type", "name",)
    def __init__(self, type: Any = None, name: Any = None, body: Any = None, **kw: Any):
        self.type: Any = type
        self.name: Any = name
        self.body: Any = [] if body is None else body
        if kw: _rest(self, kw)


class arguments(AST):
    _fields = ("posonlyargs", "args", "vararg", "kwonlyargs", "kw_defaults", "kwarg", "defaults",)
    _optional = ("vararg", "kwarg",)
    def __init__(self, posonlyargs: Any = None, args: Any = None, vararg: Any = None, kwonlyargs: Any = None, kw_defaults: Any = None, kwarg: Any = None, defaults: Any = None, **kw: Any):
        self.posonlyargs: Any = [] if posonlyargs is None else posonlyargs
        self.args: Any = [] if args is None else args
        self.vararg: Any = vararg
        self.kwonlyargs: Any = [] if kwonlyargs is None else kwonlyargs
        self.kw_defaults: Any = [] if kw_defaults is None else kw_defaults
        self.kwarg: Any = kwarg
        self.defaults: Any = [] if defaults is None else defaults
        if kw: _rest(self, kw)


class arg(AST):
    _attributes = ("lineno", "col_offset", "end_lineno", "end_col_offset")
    lineno: Any
    col_offset: Any
    end_lineno: Any
    end_col_offset: Any
    _fields = ("arg", "annotation", "type_comment",)
    _optional = ("annotation", "type_comment",)
    def __init__(self, arg: Any = None, annotation: Any = None, type_comment: Any = None, **kw: Any):
        self.arg: Any = arg
        self.annotation: Any = annotation
        self.type_comment: Any = type_comment
        if kw: _rest(self, kw)


class keyword(AST):
    _attributes = ("lineno", "col_offset", "end_lineno", "end_col_offset")
    lineno: Any
    col_offset: Any
    end_lineno: Any
    end_col_offset: Any
    _fields = ("arg", "value",)
    _optional = ("arg",)
    def __init__(self, arg: Any = None, value: Any = None, **kw: Any):
        self.arg: Any = arg
        self.value: Any = value
        if kw: _rest(self, kw)


class alias(AST):
    _attributes = ("lineno", "col_offset", "end_lineno", "end_col_offset")
    lineno: Any
    col_offset: Any
    end_lineno: Any
    end_col_offset: Any
    _fields = ("name", "asname",)
    _optional = ("asname",)
    def __init__(self, name: Any = None, asname: Any = None, **kw: Any):
        self.name: Any = name
        self.asname: Any = asname
        if kw: _rest(self, kw)


class withitem(AST):
    _fields = ("context_expr", "optional_vars",)
    _optional = ("optional_vars",)
    def __init__(self, context_expr: Any = None, optional_vars: Any = None, **kw: Any):
        self.context_expr: Any = context_expr
        self.optional_vars: Any = optional_vars
        if kw: _rest(self, kw)


class match_case(AST):
    _fields = ("pattern", "guard", "body",)
    _optional = ("guard",)
    def __init__(self, pattern: Any = None, guard: Any = None, body: Any = None, **kw: Any):
        self.pattern: Any = pattern
        self.guard: Any = guard
        self.body: Any = [] if body is None else body
        if kw: _rest(self, kw)


class type_ignore(AST):
    pass


class TypeIgnore(type_ignore):
    _fields = ("lineno", "tag",)
    def __init__(self, lineno: Any = None, tag: Any = None, **kw: Any):
        self.lineno: Any = lineno
        self.tag: Any = tag
        if kw: _rest(self, kw)


class type_param(AST):
    _attributes = ("lineno", "col_offset", "end_lineno", "end_col_offset")
    lineno: Any
    col_offset: Any
    end_lineno: Any
    end_col_offset: Any


class ParamSpec(type_param):
    _fields = ("name", "default_value",)
    _optional = ("default_value",)
    def __init__(self, name: Any = None, default_value: Any = None, **kw: Any):
        self.name: Any = name
        self.default_value: Any = default_value
        if kw: _rest(self, kw)


class TypeVar(type_param):
    _fields = ("name", "bound", "default_value",)
    _optional = ("bound", "default_value",)
    def __init__(self, name: Any = None, bound: Any = None, default_value: Any = None, **kw: Any):
        self.name: Any = name
        self.bound: Any = bound
        self.default_value: Any = default_value
        if kw: _rest(self, kw)


class TypeVarTuple(type_param):
    _fields = ("name", "default_value",)
    _optional = ("default_value",)
    def __init__(self, name: Any = None, default_value: Any = None, **kw: Any):
        self.name: Any = name
        self.default_value: Any = default_value
        if kw: _rest(self, kw)


class stmt(AST):
    _attributes = ("lineno", "col_offset", "end_lineno", "end_col_offset")
    lineno: Any
    col_offset: Any
    end_lineno: Any
    end_col_offset: Any


class AnnAssign(stmt):
    _fields = ("target", "annotation", "value", "simple",)
    _optional = ("value",)
    def __init__(self, target: Any = None, annotation: Any = None, value: Any = None, simple: Any = None, **kw: Any):
        self.target: Any = target
        self.annotation: Any = annotation
        self.value: Any = value
        self.simple: Any = simple
        if kw: _rest(self, kw)


class Assert(stmt):
    _fields = ("test", "msg",)
    _optional = ("msg",)
    def __init__(self, test: Any = None, msg: Any = None, **kw: Any):
        self.test: Any = test
        self.msg: Any = msg
        if kw: _rest(self, kw)


class Assign(stmt):
    _fields = ("targets", "value", "type_comment",)
    _optional = ("type_comment",)
    def __init__(self, targets: Any = None, value: Any = None, type_comment: Any = None, **kw: Any):
        self.targets: Any = [] if targets is None else targets
        self.value: Any = value
        self.type_comment: Any = type_comment
        if kw: _rest(self, kw)


class AsyncFor(stmt):
    _fields = ("target", "iter", "body", "orelse", "type_comment",)
    _optional = ("type_comment",)
    def __init__(self, target: Any = None, iter: Any = None, body: Any = None, orelse: Any = None, type_comment: Any = None, **kw: Any):
        self.target: Any = target
        self.iter: Any = iter
        self.body: Any = [] if body is None else body
        self.orelse: Any = [] if orelse is None else orelse
        self.type_comment: Any = type_comment
        if kw: _rest(self, kw)


class AsyncFunctionDef(stmt):
    _fields = ("name", "args", "body", "decorator_list", "returns", "type_comment", "type_params",)
    _optional = ("returns", "type_comment",)
    def __init__(self, name: Any = None, args: Any = None, body: Any = None, decorator_list: Any = None, returns: Any = None, type_comment: Any = None, type_params: Any = None, **kw: Any):
        self.name: Any = name
        self.args: Any = args
        self.body: Any = [] if body is None else body
        self.decorator_list: Any = [] if decorator_list is None else decorator_list
        self.returns: Any = returns
        self.type_comment: Any = type_comment
        self.type_params: Any = [] if type_params is None else type_params
        if kw: _rest(self, kw)


class AsyncWith(stmt):
    _fields = ("items", "body", "type_comment",)
    _optional = ("type_comment",)
    def __init__(self, items: Any = None, body: Any = None, type_comment: Any = None, **kw: Any):
        self.items: Any = [] if items is None else items
        self.body: Any = [] if body is None else body
        self.type_comment: Any = type_comment
        if kw: _rest(self, kw)


class AugAssign(stmt):
    _fields = ("target", "op", "value",)
    def __init__(self, target: Any = None, op: Any = None, value: Any = None, **kw: Any):
        self.target: Any = target
        self.op: Any = op
        self.value: Any = value
        if kw: _rest(self, kw)


class Break(stmt):
    pass


class ClassDef(stmt):
    _fields = ("name", "bases", "keywords", "body", "decorator_list", "type_params",)
    def __init__(self, name: Any = None, bases: Any = None, keywords: Any = None, body: Any = None, decorator_list: Any = None, type_params: Any = None, **kw: Any):
        self.name: Any = name
        self.bases: Any = [] if bases is None else bases
        self.keywords: Any = [] if keywords is None else keywords
        self.body: Any = [] if body is None else body
        self.decorator_list: Any = [] if decorator_list is None else decorator_list
        self.type_params: Any = [] if type_params is None else type_params
        if kw: _rest(self, kw)


class Continue(stmt):
    pass


class Delete(stmt):
    _fields = ("targets",)
    def __init__(self, targets: Any = None, **kw: Any):
        self.targets: Any = [] if targets is None else targets
        if kw: _rest(self, kw)


class Expr(stmt):
    _fields = ("value",)
    def __init__(self, value: Any = None, **kw: Any):
        self.value: Any = value
        if kw: _rest(self, kw)


class For(stmt):
    _fields = ("target", "iter", "body", "orelse", "type_comment",)
    _optional = ("type_comment",)
    def __init__(self, target: Any = None, iter: Any = None, body: Any = None, orelse: Any = None, type_comment: Any = None, **kw: Any):
        self.target: Any = target
        self.iter: Any = iter
        self.body: Any = [] if body is None else body
        self.orelse: Any = [] if orelse is None else orelse
        self.type_comment: Any = type_comment
        if kw: _rest(self, kw)


class FunctionDef(stmt):
    _fields = ("name", "args", "body", "decorator_list", "returns", "type_comment", "type_params",)
    _optional = ("returns", "type_comment",)
    def __init__(self, name: Any = None, args: Any = None, body: Any = None, decorator_list: Any = None, returns: Any = None, type_comment: Any = None, type_params: Any = None, **kw: Any):
        self.name: Any = name
        self.args: Any = args
        self.body: Any = [] if body is None else body
        self.decorator_list: Any = [] if decorator_list is None else decorator_list
        self.returns: Any = returns
        self.type_comment: Any = type_comment
        self.type_params: Any = [] if type_params is None else type_params
        if kw: _rest(self, kw)


class Global(stmt):
    _fields = ("names",)
    def __init__(self, names: Any = None, **kw: Any):
        self.names: Any = [] if names is None else names
        if kw: _rest(self, kw)


class If(stmt):
    _fields = ("test", "body", "orelse",)
    def __init__(self, test: Any = None, body: Any = None, orelse: Any = None, **kw: Any):
        self.test: Any = test
        self.body: Any = [] if body is None else body
        self.orelse: Any = [] if orelse is None else orelse
        if kw: _rest(self, kw)


class Import(stmt):
    _fields = ("names",)
    def __init__(self, names: Any = None, **kw: Any):
        self.names: Any = [] if names is None else names
        if kw: _rest(self, kw)


class ImportFrom(stmt):
    _fields = ("module", "names", "level",)
    _optional = ("module", "level",)
    def __init__(self, module: Any = None, names: Any = None, level: Any = None, **kw: Any):
        self.module: Any = module
        self.names: Any = [] if names is None else names
        self.level: Any = level
        if kw: _rest(self, kw)


class Match(stmt):
    _fields = ("subject", "cases",)
    def __init__(self, subject: Any = None, cases: Any = None, **kw: Any):
        self.subject: Any = subject
        self.cases: Any = [] if cases is None else cases
        if kw: _rest(self, kw)


class Nonlocal(stmt):
    _fields = ("names",)
    def __init__(self, names: Any = None, **kw: Any):
        self.names: Any = [] if names is None else names
        if kw: _rest(self, kw)


class Pass(stmt):
    pass


class Raise(stmt):
    _fields = ("exc", "cause",)
    _optional = ("exc", "cause",)
    def __init__(self, exc: Any = None, cause: Any = None, **kw: Any):
        self.exc: Any = exc
        self.cause: Any = cause
        if kw: _rest(self, kw)


class Return(stmt):
    _fields = ("value",)
    _optional = ("value",)
    def __init__(self, value: Any = None, **kw: Any):
        self.value: Any = value
        if kw: _rest(self, kw)


class Try(stmt):
    _fields = ("body", "handlers", "orelse", "finalbody",)
    def __init__(self, body: Any = None, handlers: Any = None, orelse: Any = None, finalbody: Any = None, **kw: Any):
        self.body: Any = [] if body is None else body
        self.handlers: Any = [] if handlers is None else handlers
        self.orelse: Any = [] if orelse is None else orelse
        self.finalbody: Any = [] if finalbody is None else finalbody
        if kw: _rest(self, kw)


class TryStar(stmt):
    _fields = ("body", "handlers", "orelse", "finalbody",)
    def __init__(self, body: Any = None, handlers: Any = None, orelse: Any = None, finalbody: Any = None, **kw: Any):
        self.body: Any = [] if body is None else body
        self.handlers: Any = [] if handlers is None else handlers
        self.orelse: Any = [] if orelse is None else orelse
        self.finalbody: Any = [] if finalbody is None else finalbody
        if kw: _rest(self, kw)


class TypeAlias(stmt):
    _fields = ("name", "type_params", "value",)
    def __init__(self, name: Any = None, type_params: Any = None, value: Any = None, **kw: Any):
        self.name: Any = name
        self.type_params: Any = [] if type_params is None else type_params
        self.value: Any = value
        if kw: _rest(self, kw)


class While(stmt):
    _fields = ("test", "body", "orelse",)
    def __init__(self, test: Any = None, body: Any = None, orelse: Any = None, **kw: Any):
        self.test: Any = test
        self.body: Any = [] if body is None else body
        self.orelse: Any = [] if orelse is None else orelse
        if kw: _rest(self, kw)


class With(stmt):
    _fields = ("items", "body", "type_comment",)
    _optional = ("type_comment",)
    def __init__(self, items: Any = None, body: Any = None, type_comment: Any = None, **kw: Any):
        self.items: Any = [] if items is None else items
        self.body: Any = [] if body is None else body
        self.type_comment: Any = type_comment
        if kw: _rest(self, kw)


class expr(AST):
    _attributes = ("lineno", "col_offset", "end_lineno", "end_col_offset")
    lineno: Any
    col_offset: Any
    end_lineno: Any
    end_col_offset: Any


class Attribute(expr):
    _fields = ("value", "attr", "ctx",)
    def __init__(self, value: Any = None, attr: Any = None, ctx: Any = None, **kw: Any):
        self.value: Any = value
        self.attr: Any = attr
        self.ctx: Any = _LOAD if ctx is None else ctx
        if kw: _rest(self, kw)


class Await(expr):
    _fields = ("value",)
    def __init__(self, value: Any = None, **kw: Any):
        self.value: Any = value
        if kw: _rest(self, kw)


class BinOp(expr):
    _fields = ("left", "op", "right",)
    def __init__(self, left: Any = None, op: Any = None, right: Any = None, **kw: Any):
        self.left: Any = left
        self.op: Any = op
        self.right: Any = right
        if kw: _rest(self, kw)


class BoolOp(expr):
    _fields = ("op", "values",)
    def __init__(self, op: Any = None, values: Any = None, **kw: Any):
        self.op: Any = op
        self.values: Any = [] if values is None else values
        if kw: _rest(self, kw)


class Call(expr):
    _fields = ("func", "args", "keywords",)
    def __init__(self, func: Any = None, args: Any = None, keywords: Any = None, **kw: Any):
        self.func: Any = func
        self.args: Any = [] if args is None else args
        self.keywords: Any = [] if keywords is None else keywords
        if kw: _rest(self, kw)


class Compare(expr):
    _fields = ("left", "ops", "comparators",)
    def __init__(self, left: Any = None, ops: Any = None, comparators: Any = None, **kw: Any):
        self.left: Any = left
        self.ops: Any = [] if ops is None else ops
        self.comparators: Any = [] if comparators is None else comparators
        if kw: _rest(self, kw)


class Constant(expr):
    _fields = ("value", "kind",)
    _optional = ("kind",)
    def __init__(self, value: Any = None, kind: Any = None, **kw: Any):
        self.value: Any = value
        self.kind: Any = kind
        if kw: _rest(self, kw)


class Dict(expr):
    _fields = ("keys", "values",)
    def __init__(self, keys: Any = None, values: Any = None, **kw: Any):
        self.keys: Any = [] if keys is None else keys
        self.values: Any = [] if values is None else values
        if kw: _rest(self, kw)


class DictComp(expr):
    _fields = ("key", "value", "generators",)
    def __init__(self, key: Any = None, value: Any = None, generators: Any = None, **kw: Any):
        self.key: Any = key
        self.value: Any = value
        self.generators: Any = [] if generators is None else generators
        if kw: _rest(self, kw)


class FormattedValue(expr):
    _fields = ("value", "conversion", "format_spec",)
    _optional = ("format_spec",)
    def __init__(self, value: Any = None, conversion: Any = None, format_spec: Any = None, **kw: Any):
        self.value: Any = value
        self.conversion: Any = conversion
        self.format_spec: Any = format_spec
        if kw: _rest(self, kw)


class GeneratorExp(expr):
    _fields = ("elt", "generators",)
    def __init__(self, elt: Any = None, generators: Any = None, **kw: Any):
        self.elt: Any = elt
        self.generators: Any = [] if generators is None else generators
        if kw: _rest(self, kw)


class IfExp(expr):
    _fields = ("test", "body", "orelse",)
    def __init__(self, test: Any = None, body: Any = None, orelse: Any = None, **kw: Any):
        self.test: Any = test
        self.body: Any = body
        self.orelse: Any = orelse
        if kw: _rest(self, kw)


class Interpolation(expr):
    _fields = ("value", "str", "conversion", "format_spec",)
    _optional = ("format_spec",)
    def __init__(self, value: Any = None, str: Any = None, conversion: Any = None, format_spec: Any = None, **kw: Any):
        self.value: Any = value
        self.str: Any = str
        self.conversion: Any = conversion
        self.format_spec: Any = format_spec
        if kw: _rest(self, kw)


class JoinedStr(expr):
    _fields = ("values",)
    def __init__(self, values: Any = None, **kw: Any):
        self.values: Any = [] if values is None else values
        if kw: _rest(self, kw)


class Lambda(expr):
    _fields = ("args", "body",)
    def __init__(self, args: Any = None, body: Any = None, **kw: Any):
        self.args: Any = args
        self.body: Any = body
        if kw: _rest(self, kw)


class List(expr):
    _fields = ("elts", "ctx",)
    def __init__(self, elts: Any = None, ctx: Any = None, **kw: Any):
        self.elts: Any = [] if elts is None else elts
        self.ctx: Any = _LOAD if ctx is None else ctx
        if kw: _rest(self, kw)


class ListComp(expr):
    _fields = ("elt", "generators",)
    def __init__(self, elt: Any = None, generators: Any = None, **kw: Any):
        self.elt: Any = elt
        self.generators: Any = [] if generators is None else generators
        if kw: _rest(self, kw)


class Name(expr):
    _fields = ("id", "ctx",)
    def __init__(self, id: Any = None, ctx: Any = None, **kw: Any):
        self.id: Any = id
        self.ctx: Any = _LOAD if ctx is None else ctx
        if kw: _rest(self, kw)


class NamedExpr(expr):
    _fields = ("target", "value",)
    def __init__(self, target: Any = None, value: Any = None, **kw: Any):
        self.target: Any = target
        self.value: Any = value
        if kw: _rest(self, kw)


class Set(expr):
    _fields = ("elts",)
    def __init__(self, elts: Any = None, **kw: Any):
        self.elts: Any = [] if elts is None else elts
        if kw: _rest(self, kw)


class SetComp(expr):
    _fields = ("elt", "generators",)
    def __init__(self, elt: Any = None, generators: Any = None, **kw: Any):
        self.elt: Any = elt
        self.generators: Any = [] if generators is None else generators
        if kw: _rest(self, kw)


class Slice(expr):
    _fields = ("lower", "upper", "step",)
    _optional = ("lower", "upper", "step",)
    def __init__(self, lower: Any = None, upper: Any = None, step: Any = None, **kw: Any):
        self.lower: Any = lower
        self.upper: Any = upper
        self.step: Any = step
        if kw: _rest(self, kw)


class Param(expr_context):
    _fields = ()


class AugLoad(expr_context):
    _fields = ()


class AugStore(expr_context):
    _fields = ()


class Index(expr):
    """No tree has one since Python 3.9: a program names it for older ones."""
    _fields = ("value",)
    def __init__(self, value: Any = None, **kw: Any):
        self.value: Any = value
        if kw: _rest(self, kw)


class ExtSlice(expr):
    _fields = ("dims",)
    def __init__(self, dims: Any = None, **kw: Any):
        self.dims: Any = [] if dims is None else dims
        if kw: _rest(self, kw)


class Starred(expr):
    _fields = ("value", "ctx",)
    def __init__(self, value: Any = None, ctx: Any = None, **kw: Any):
        self.value: Any = value
        self.ctx: Any = _LOAD if ctx is None else ctx
        if kw: _rest(self, kw)


class Subscript(expr):
    _fields = ("value", "slice", "ctx",)
    def __init__(self, value: Any = None, slice: Any = None, ctx: Any = None, **kw: Any):
        self.value: Any = value
        self.slice: Any = slice
        self.ctx: Any = _LOAD if ctx is None else ctx
        if kw: _rest(self, kw)


class TemplateStr(expr):
    _fields = ("values",)
    def __init__(self, values: Any = None, **kw: Any):
        self.values: Any = [] if values is None else values
        if kw: _rest(self, kw)


class Tuple(expr):
    _fields = ("elts", "ctx",)
    def __init__(self, elts: Any = None, ctx: Any = None, **kw: Any):
        self.elts: Any = [] if elts is None else elts
        self.ctx: Any = _LOAD if ctx is None else ctx
        if kw: _rest(self, kw)


class UnaryOp(expr):
    _fields = ("op", "operand",)
    def __init__(self, op: Any = None, operand: Any = None, **kw: Any):
        self.op: Any = op
        self.operand: Any = operand
        if kw: _rest(self, kw)


class Yield(expr):
    _fields = ("value",)
    _optional = ("value",)
    def __init__(self, value: Any = None, **kw: Any):
        self.value: Any = value
        if kw: _rest(self, kw)


class YieldFrom(expr):
    _fields = ("value",)
    def __init__(self, value: Any = None, **kw: Any):
        self.value: Any = value
        if kw: _rest(self, kw)


class pattern(AST):
    _attributes = ("lineno", "col_offset", "end_lineno", "end_col_offset")
    lineno: Any
    col_offset: Any
    end_lineno: Any
    end_col_offset: Any


class MatchAs(pattern):
    _fields = ("pattern", "name",)
    _optional = ("pattern", "name",)
    def __init__(self, pattern: Any = None, name: Any = None, **kw: Any):
        self.pattern: Any = pattern
        self.name: Any = name
        if kw: _rest(self, kw)


class MatchClass(pattern):
    _fields = ("cls", "patterns", "kwd_attrs", "kwd_patterns",)
    def __init__(self, cls: Any = None, patterns: Any = None, kwd_attrs: Any = None, kwd_patterns: Any = None, **kw: Any):
        self.cls: Any = cls
        self.patterns: Any = [] if patterns is None else patterns
        self.kwd_attrs: Any = [] if kwd_attrs is None else kwd_attrs
        self.kwd_patterns: Any = [] if kwd_patterns is None else kwd_patterns
        if kw: _rest(self, kw)


class MatchMapping(pattern):
    _fields = ("keys", "patterns", "rest",)
    _optional = ("rest",)
    def __init__(self, keys: Any = None, patterns: Any = None, rest: Any = None, **kw: Any):
        self.keys: Any = [] if keys is None else keys
        self.patterns: Any = [] if patterns is None else patterns
        self.rest: Any = rest
        if kw: _rest(self, kw)


class MatchOr(pattern):
    _fields = ("patterns",)
    def __init__(self, patterns: Any = None, **kw: Any):
        self.patterns: Any = [] if patterns is None else patterns
        if kw: _rest(self, kw)


class MatchSequence(pattern):
    _fields = ("patterns",)
    def __init__(self, patterns: Any = None, **kw: Any):
        self.patterns: Any = [] if patterns is None else patterns
        if kw: _rest(self, kw)


class MatchSingleton(pattern):
    _fields = ("value",)
    def __init__(self, value: Any = None, **kw: Any):
        self.value: Any = value
        if kw: _rest(self, kw)


class MatchStar(pattern):
    _fields = ("name",)
    _optional = ("name",)
    def __init__(self, name: Any = None, **kw: Any):
        self.name: Any = name
        if kw: _rest(self, kw)


class MatchValue(pattern):
    _fields = ("value",)
    def __init__(self, value: Any = None, **kw: Any):
        self.value: Any = value
        if kw: _rest(self, kw)


# ---- tokens ----------------------------------------------------------------

_NAME = 1
_NUM = 2
_STR = 3
_OP = 4
_NL = 5
_IN = 6
_OUT = 7
_EOF = 8
_FS = 9             # f" or t"
_FM = 10            # the text between its fields
_FE = 11            # its closing quote

_KEYWORDS = {"False", "None", "True", "and", "as", "assert", "async", "await", "break", "class",
             "continue", "def", "del", "elif", "else", "except", "finally", "for", "from", "global",
             "if", "import", "in", "is", "lambda", "nonlocal", "not", "or", "pass", "raise",
             "return", "try", "while", "with", "yield"}
_OPS3 = {"**=", "//=", ">>=", "<<=", "..."}
_OPS2 = {"**", "//", ">>", "<<", "<=", ">=", "==", "!=", "->", "+=", "-=", "*=", "/=", "%=",
         "&=", "|=", "^=", "@=", ":="}
_PREFIX = {"r", "b", "u", "br", "rb", "f", "t", "fr", "rf", "tr", "rt"}


class _Quoted:
    """An f-string that is being read."""

    def __init__(self, quote: bytes, raw: bool, line: int, col: int):
        self.quote: bytes = quote
        self.raw: bool = raw
        self.line: int = line
        self.col: int = col
        self.depths: list = []      # bracket depth of each open field
        self.specs: list = []       # whether that field is in its format


class _Lexer:
    def __init__(self, src: bytes, filename: str):
        self.src: bytes = src
        self.filename: str = filename
        self.kinds: list = []
        self.vals: list = []        # the text of an operator or a keyword, else ""
        self.texts: list = []
        self.starts: list = []
        self.ends: list = []
        self.lines: list = []
        self.cols: list = []
        self.elines: list = []
        self.ecols: list = []
        self.line: int = 1
        self.bol: int = 0           # where the present line starts
        self.quoted: list = []

    def fail(self, msg: str, line: int, col: int) -> Any:
        text = self.src.split(b"\n")[line - 1].decode("utf-8", "replace") if line > 0 else ""
        n = len(text.encode()[:col].decode("utf-8", "replace")) + 1
        return SyntaxError(msg, (self.filename, line, n, text + "\n", line, n))

    def put(self, kind: int, val: str, text: str, a: int, b: int, line: int, col: int) -> None:
        self.kinds.append(kind)
        self.vals.append(val)
        self.texts.append(text)
        self.starts.append(a)
        self.ends.append(b)
        self.lines.append(line)
        self.cols.append(col)
        self.elines.append(self.line)
        self.ecols.append(b - self.bol)

    def run(self) -> None:
        s: bytes = self.src
        n: int = len(s)
        i: int = 0
        depth: int = 0
        fresh: bool = True
        indents: list = [0]
        opened: list = []
        while True:
            if self.quoted:
                q: _Quoted = self.quoted[-1]
                if not q.depths or q.specs[-1]:
                    i = self.between(i, n, q)
                    if i < n and s[i] == 123 and self.kinds[-1] != _FE:       # {
                        q.depths.append(depth)
                        q.specs.append(False)
                        self.put(_OP, "{", "{", i, i + 1, self.line, i - self.bol)
                        i += 1
                        depth += 1
                    elif i < n and s[i] == 125 and self.kinds[-1] != _FE and q.depths:
                        q.depths.pop()
                        q.specs.pop()
                        self.put(_OP, "}", "}", i, i + 1, self.line, i - self.bol)
                        i += 1
                        depth -= 1
                    continue
            if fresh and depth == 0:
                w = 0
                k = i
                while k < n:
                    c = s[k]
                    if c == 32:
                        w += 1
                    elif c == 9:
                        w = (w // 8 + 1) * 8
                    elif c == 12:
                        w = 0
                    else:
                        break
                    k += 1
                i = k
                if k >= n:
                    break
                c = s[k]
                if c != 10 and c != 35 and not (c == 92 and k + 1 < n and s[k + 1] == 10):
                    fresh = False
                    if w > indents[-1]:
                        indents.append(w)
                        self.put(_IN, "", "", i, i, self.line, i - self.bol)
                    else:
                        while w < indents[-1]:
                            indents.pop()
                            self.put(_OUT, "", "", i, i, self.line, i - self.bol)
                        if w != indents[-1]:
                            e = self.fail("unindent does not match any outer indentation level", self.line, i - self.bol)
                            raise IndentationError(e.msg, (self.filename, e.lineno, e.offset, e.text, e.lineno, e.offset))
            if i >= n:
                break
            c = s[i]
            if c == 32 or c == 9 or c == 12:
                i += 1
                continue
            if c == 35:
                while i < n and s[i] != 10:
                    i += 1
                continue
            if c == 10:
                if not fresh and depth == 0:
                    self.put(_NL, "", "\n", i, i, self.line, i - self.bol)
                    fresh = True
                i += 1
                self.line += 1
                self.bol = i
                continue
            if c == 92:
                if i + 1 < n and s[i + 1] == 10:
                    i += 2
                    self.line += 1
                    self.bol = i
                    if i >= n:
                        raise self.fail("unexpected EOF while parsing", self.line - 1, 0)
                    continue
                raise self.fail("unexpected character after line continuation character", self.line, i - self.bol)
            a = i
            col = i - self.bol
            if (97 <= c <= 122) or (65 <= c <= 90) or c == 95 or c >= 128:
                while (97 <= c <= 122) or (65 <= c <= 90) or c == 95 or (48 <= c <= 57) or c >= 128:
                    i += 1
                    if i >= n:
                        break
                    c = s[i]
                word: str = s[a:i].decode()
                if i < n and (c == 34 or c == 39) and i - a < 3 and word.lower() in _PREFIX:
                    i = self.string(a, i, n, word.lower())
                    continue
                if word in _KEYWORDS:
                    self.put(_OP, word, word, a, i, self.line, col)
                else:
                    if not word.isascii():
                        import unicodedata
                        word = unicodedata.normalize("NFKC", word)
                        if not word.isidentifier():
                            for ch in word:
                                if not ("a" + ch).isidentifier():
                                    raise self.fail("invalid character '" + ch + "' (U+" + format(ord(ch), "04X") + ")",
                                                    self.line, col)
                    self.put(_NAME, "", word, a, i, self.line, col)
                continue
            if (48 <= c <= 57) or (c == 46 and i + 1 < n and 48 <= s[i + 1] <= 57):
                i = self.number(i, n)
                self.put(_NUM, "", s[a:i].decode(), a, i, self.line, col)
                if i < n:
                    c = s[i]
                    if (97 <= c <= 122) or (65 <= c <= 90) or c == 95:
                        k = i
                        while k < n and ((97 <= s[k] <= 122) or (65 <= s[k] <= 90)):
                            k += 1
                        if s[i:k].decode() not in ("and", "or", "if", "else", "in", "is", "not", "for"):
                            raise self.fail("invalid decimal literal", self.line, i - 1 - self.bol)
                continue
            if c == 34 or c == 39:
                i = self.string(a, i, n, "")
                continue
            op: str = chr(c)
            if self.quoted:
                q = self.quoted[-1]
                if q.depths and q.depths[-1] + 1 == depth:
                    if c == 58:                                     # its format
                        self.put(_OP, ":", ":", i, i + 1, self.line, col)
                        i += 1
                        q.specs[-1] = True
                        continue
                    if c == 125:
                        self.put(_OP, "}", "}", i, i + 1, self.line, col)
                        i += 1
                        depth -= 1
                        q.depths.pop()
                        q.specs.pop()
                        continue
                    if c == 33 and not (i + 1 < n and s[i + 1] == 61):
                        self.put(_OP, "!", "!", i, i + 1, self.line, col)
                        i += 1
                        continue
            if c == 40 or c == 91 or c == 123:
                depth += 1
                opened.append(op)
                opened.append(self.line)
                opened.append(col)
            elif c == 41 or c == 93 or c == 125:
                if not opened:
                    raise self.fail("unmatched '" + op + "'", self.line, col)
                opened.pop()
                opened.pop()
                was = opened.pop()
                if was + op not in ("()", "[]", "{}"):
                    raise self.fail("closing parenthesis '" + op + "' does not match opening parenthesis '" + was + "'",
                                    self.line, col)
                depth -= 1
            elif c != 44:
                if i + 1 < n and s[i + 1] < 128:
                    two = op + chr(s[i + 1])
                    if i + 2 < n and s[i + 2] < 128 and two + chr(s[i + 2]) in _OPS3:
                        op = two + chr(s[i + 2])
                    elif two in _OPS2:
                        op = two
                if op in ("!", "$", "?", "`") or c < 32:
                    raise self.fail("invalid syntax", self.line, col)
            i += len(op)
            self.put(_OP, op, op, a, i, self.line, col)
        if self.quoted:
            q = self.quoted[-1]
            raise self.fail("'{' was never closed" if q.depths else "unterminated f-string literal", q.line, q.col)
        if opened:
            raise self.fail("'" + opened[-3] + "' was never closed", opened[-2], opened[-1])
        if not fresh:
            self.put(_NL, "", "", n, n, self.line, n - self.bol)
        for k in range(len(indents) - 1):
            self.put(_OUT, "", "", n, n, self.line, 0)
        self.put(_EOF, "", "", n, n, self.line, 0)

    def number(self, i: int, n: int) -> int:
        s: bytes = self.src
        if s[i] == 48 and i + 1 < n and s[i + 1] in b"xXoObB":
            i += 2
            while i < n and ((48 <= s[i] <= 57) or (97 <= s[i] <= 102) or (65 <= s[i] <= 70) or s[i] == 95):
                i += 1
            return i
        while i < n and ((48 <= s[i] <= 57) or s[i] == 95):
            i += 1
        if i < n and s[i] == 46:
            i += 1
            while i < n and ((48 <= s[i] <= 57) or s[i] == 95):
                i += 1
        if i < n and (s[i] == 101 or s[i] == 69):
            k = i + 1
            if k < n and (s[k] == 43 or s[k] == 45):
                k += 1
            if k < n and 48 <= s[k] <= 57:
                i = k
                while i < n and ((48 <= s[i] <= 57) or s[i] == 95):
                    i += 1
        if i < n and (s[i] == 106 or s[i] == 74):
            i += 1
        return i

    def string(self, a: int, i: int, n: int, prefix: str) -> int:
        """The string whose prefix is at a and whose quote at i."""
        s: bytes = self.src
        line = self.line
        col = a - self.bol
        q = s[i]
        long = i + 2 < n and s[i + 1] == q and s[i + 2] == q
        b = i + 3 if long else i + 1
        if "f" in prefix or "t" in prefix:
            self.put(_FS, "", prefix, a, b, line, col)
            self.quoted.append(_Quoted(s[i:b], "r" in prefix, line, col))
            return b
        i = b
        while True:
            if i >= n:
                kind = "triple-quoted string" if long else "string"
                raise self.fail("unterminated " + kind + " literal (detected at line " +
                                str(self.line - (1 if s[n - 1] == 10 else 0)) + ")", line, col)
            c = s[i]
            if c == 92:
                i += 1
                if i < n and s[i] == 10:
                    self.line += 1
                    self.bol = i + 1
                i += 1
                continue
            if c == 10:
                if not long:
                    raise self.fail("unterminated string literal (detected at line " + str(line) + ")", line, col)
                self.line += 1
                self.bol = i + 1
            elif c == q and (not long or (i + 2 < n and s[i + 1] == q and s[i + 2] == q)):
                i += 3 if long else 1
                break
            i += 1
        self.put(_STR, "", prefix, a, i, line, col)
        return i

    def between(self, i: int, n: int, q: _Quoted) -> int:
        """The text of an f-string from i on, up to a field, its end, or the end of a format."""
        s: bytes = self.src
        a = i
        line = self.line
        col = i - self.bol
        spec = len(q.depths) > 0
        quote: bytes = q.quote
        first = quote[0]
        m = len(quote)
        while True:
            if i >= n:
                raise self.fail("unterminated " + ("triple-quoted " if m == 3 else "") + "f-string literal (detected at line " +
                                str(self.line) + ")", q.line, q.col)
            c = s[i]
            if c == 92:
                if i + 1 < n and (s[i + 1] == 123 or s[i + 1] == 125):
                    i += 1
                    continue
                if not q.raw and i + 2 < n and s[i + 1] == 78 and s[i + 2] == 123:     # \N{name}
                    while i < n and s[i] != 125:
                        i += 1
                    i += 1
                    continue
                i += 1
                if i < n and s[i] == 10:
                    self.line += 1
                    self.bol = i + 1
                i += 1
                continue
            if c == 10:
                if m == 1:
                    if spec:
                        raise self.fail("f-string: newlines are not allowed in format specifiers for single quoted f-strings",
                                        self.line, i - self.bol)
                    raise self.fail("unterminated f-string literal (detected at line " + str(self.line) + ")", q.line, q.col)
                self.line += 1
                self.bol = i + 1
            elif c == first and (m == 1 or s[i:i + 3] == quote):
                if i > a:
                    self.put(_FM, "", "", a, i, line, col)
                self.put(_FE, "", "", i, i + m, self.line, i - self.bol)
                self.quoted.pop()
                return i + m
            elif c == 123:
                if not spec and i + 1 < n and s[i + 1] == 123:
                    i += 2
                    continue
                break
            elif c == 125:
                if spec:
                    break
                if i + 1 < n and s[i + 1] == 125:
                    i += 2
                    continue
                raise self.fail("f-string: single '}' is not allowed", self.line, i - self.bol)
            i += 1
        if i > a:
            self.put(_FM, "", "", a, i, line, col)
        return i


# ---- the text of a string literal ------------------------------------------

_ESC = {"n": "\n", "t": "\t", "r": "\r", "\\": "\\", "'": "'", '"': '"', "a": "\a", "b": "\b",
        "f": "\f", "v": "\v", "\n": ""}


def _hexed(s: str, i: int, n: int) -> int:
    part = s[i:i + n]
    if len(part) < n:
        return -1
    for ch in part:
        if ch not in "0123456789abcdefABCDEF":
            return -1
    return int(part, 16)


def _escapes(s: str, wide: bool) -> str:
    if "\\" not in s:
        return s
    out = []
    i = 0
    n = len(s)
    while i < n:
        k = s.find("\\", i)
        if k < 0:
            out.append(s[i:])
            break
        if k > i:
            out.append(s[i:k])
        c = s[k + 1:k + 2]
        i = k + 2
        if c in _ESC:
            out.append(_ESC[c])
        elif c != "" and c in "01234567":
            v = 0
            i = k + 1
            while i < n and i < k + 4 and s[i] in "01234567":
                v = v * 8 + int(s[i])
                i += 1
            out.append(chr(v if wide else v & 255))
        elif c == "x" or (wide and (c == "u" or c == "U")):
            w = 2 if c == "x" else 4 if c == "u" else 8
            v = _hexed(s, i, w)
            if v < 0 or v > 0x10FFFF:
                if not wide:
                    raise SyntaxError("(value error) invalid \\x escape at position " + str(k))
                shape = "\\xXX" if w == 2 else "\\uXXXX" if w == 4 else "\\UXXXXXXXX"
                e = i
                while e < min(n, i + w) and s[e] in "0123456789abcdefABCDEF":
                    e += 1
                raise SyntaxError("(unicode error) 'unicodeescape' codec can't decode bytes in position " + str(k) + "-" +
                                  str(e - 1) + (": illegal Unicode character" if v >= 0 else ": truncated " + shape + " escape"))
            out.append(chr(v))
            i += w
        elif wide and c == "N" and s[i:i + 1] == "{" and s.find("}", i) > 0:
            e = s.find("}", i)
            import unicodedata
            try:
                out.append(unicodedata.lookup(s[i + 1:e]))
            except KeyError:
                raise SyntaxError("(unicode error) 'unicodeescape' codec can't decode bytes in position " + str(k) + "-" +
                                  str(e) + ": unknown Unicode character name") from None
            i = e + 1
        else:
            out.append("\\" + c)
    return "".join(out)


def _number(text: str) -> Any:
    t = text.replace("_", "").lower()
    if t[:2] == "0x":
        return int(t[2:], 16)
    if t[:2] == "0o":
        return int(t[2:], 8)
    if t[:2] == "0b":
        return int(t[2:], 2)
    if t[-1] == "j":
        return complex(0.0, float(t[:-1]))
    if "." in t or "e" in t:
        return float(t)
    if t[0] == "0" and len(t) > 1 and t.strip("0") != "":
        raise SyntaxError("leading zeros in decimal integer literals are not permitted; use an 0o prefix for octal integers")
    return int(t)


# ---- the parser ------------------------------------------------------------

_BINARY = {"|": 1, "^": 2, "&": 3, "<<": 4, ">>": 4, "+": 5, "-": 5, "*": 6, "/": 6, "//": 6, "%": 6, "@": 6}
_BINOPS = {"|": BitOr(), "^": BitXor(), "&": BitAnd(), "<<": LShift(), ">>": RShift(), "+": Add(), "-": Sub(),
           "*": Mult(), "/": Div(), "//": FloorDiv(), "%": Mod(), "@": MatMult(), "**": Pow()}
_COMPARE = {"==": Eq(), "!=": NotEq(), "<": Lt(), "<=": LtE(), ">": Gt(), ">=": GtE()}
_UNARY = {"-": USub(), "+": UAdd(), "~": Invert()}
_NOT = Not()
_AND = And()
_OR = Or()
_IS = Is()
_ISNOT = IsNot()
_IN_ = In()
_NOTIN = NotIn()
_AUGMENTED = {"+=": "+", "-=": "-", "*=": "*", "/=": "/", "//=": "//", "%=": "%", "@=": "@", "&=": "&",
              "|=": "|", "^=": "^", ">>=": ">>", "<<=": "<<", "**=": "**"}
_STOPS = {")", "]", "}", ":", "=", ";", "!", "in", "for", "if", "else", "as", "from", "async", ""} | set(_AUGMENTED)


class _Parser:
    def __init__(self, lx: _Lexer):
        self.lx: _Lexer = lx
        self.kinds: list = lx.kinds
        self.vals: list = lx.vals
        self.texts: list = lx.texts
        self.p: int = 0
        self.v: str = lx.vals[0]    # the operator or the keyword at hand, or ""
        self.k: int = lx.kinds[0]
        self.tail: str = ""

    # -- moving about

    def next(self) -> None:
        self.p += 1
        self.v = self.vals[self.p]
        self.k = self.kinds[self.p]

    def back(self, p: int) -> None:
        self.p = p
        self.v = self.vals[p]
        self.k = self.kinds[p]

    def fail(self, msg: str = "invalid syntax") -> Any:
        return self.fail_at(msg, self.p)

    def fail_at(self, msg: str, p: int) -> Any:
        lx = self.lx
        line = lx.lines[p]
        e = lx.fail(msg, line, lx.cols[p])
        if lx.elines[p] == line:
            e.end_offset = e.offset + lx.ecols[p] - lx.cols[p]
        if self.kinds[p] == _NL and lx.starts[p] == lx.ends[p]:
            e.end_offset = e.offset + 1
        if self.kinds[p] == _IN and msg == "invalid syntax":
            return IndentationError("unexpected indent", (lx.filename, line, e.offset, e.text, line, e.offset))
        return e

    def fail_from(self, msg: str, a: int, last: int = -1) -> Any:
        """An error over the tokens from a to the last one read."""
        lx = self.lx
        e = self.fail_at(msg, a)
        p = last if last >= 0 else self.p - 1
        e.end_lineno = lx.elines[p]
        e.end_offset = len(lx.src[lx.starts[a] - lx.cols[a]:lx.ends[p]].decode().split("\n")[-1]) + 1
        return e

    def comma(self, a: int) -> Any:
        if self.k == _OP or self.k == _NL or self.k == _EOF:
            return self.fail()
        return self.fail_from("invalid syntax. Perhaps you forgot a comma?", a, self.p)

    def expect(self, v: str) -> None:
        if self.v != v:
            raise self.fail("expected '" + v + "'" if v == ":" or v == "(" else "invalid syntax")
        self.next()

    def name(self) -> str:
        if self.k != _NAME:
            raise self.fail()
        t: str = self.texts[self.p]
        self.next()
        return t

    def fin(self, node: Any, start: int) -> Any:
        """The place of a node: from token `start` to the last one read."""
        lx = self.lx
        e = self.p - 1
        while e > start and 5 <= self.kinds[e] <= 7:
            e -= 1
        node.lineno = lx.lines[start]
        node.col_offset = lx.cols[start]
        node.end_lineno = lx.elines[e]
        node.end_col_offset = lx.ecols[e]
        return node

    # -- expressions

    def star_list(self) -> Any:
        """`a, *b, c`: one expression, or the tuple of them."""
        a = self.p
        x = self.star_item()
        if self.v != ",":
            return x
        items = [x]
        while self.v == ",":
            self.next()
            if self.k == _NL or self.k == _EOF or (self.v in _STOPS and self.v != ""):
                break
            items.append(self.star_item())
        return self.fin(Tuple(items, _LOAD), a)

    def star_item(self) -> Any:
        if self.v == "*":
            a = self.p
            self.next()
            x = self.binary(1)
            return self.fin(Starred(x, _LOAD), a)
        return self.expr()

    def named(self) -> Any:
        if self.k == _NAME and self.vals[self.p + 1] == ":=":
            a = self.p
            t = self.fin_next(Name(self.texts[a], _STORE), a)
            self.next()
            x = self.expr()
            return self.fin(NamedExpr(t, x), a)
        return self.expr()

    def star_named(self) -> Any:
        if self.v == "*":
            return self.star_item()
        return self.named()

    def fin_next(self, node: Any, a: int) -> Any:
        self.next()
        return self.fin(node, a)

    def expr(self) -> Any:
        if self.v == "lambda":
            return self.lambda_()
        a = self.p
        x = self.or_()
        if self.v == "if":
            self.next()
            t = self.or_()
            if self.v != "else":
                raise self.fail_from("expected 'else' after 'if' expression", a)
            self.next()
            e = self.expr()
            return self.fin(IfExp(t, x, e), a)
        return x

    def or_(self) -> Any:
        a = self.p
        x = self.and_()
        if self.v != "or":
            return x
        items = [x]
        while self.v == "or":
            self.next()
            items.append(self.and_())
        return self.fin(BoolOp(_OR, items), a)

    def and_(self) -> Any:
        a = self.p
        x = self.not_()
        if self.v != "and":
            return x
        items = [x]
        while self.v == "and":
            self.next()
            items.append(self.not_())
        return self.fin(BoolOp(_AND, items), a)

    def not_(self) -> Any:
        if self.v == "not":
            a = self.p
            self.next()
            x = self.not_()
            return self.fin(UnaryOp(_NOT, x), a)
        a = self.p
        x = self.binary(1)
        v = self.v
        if v == "" or not (v in _COMPARE or v == "in" or v == "is" or v == "not"):
            return x
        ops = []
        items = []
        while True:
            v = self.v
            if v in _COMPARE:
                ops.append(_COMPARE[v])
            elif v == "in":
                ops.append(_IN_)
            elif v == "is":
                if self.vals[self.p + 1] == "not":
                    self.next()
                    ops.append(_ISNOT)
                else:
                    ops.append(_IS)
            elif v == "not" and self.vals[self.p + 1] == "in":
                self.next()
                ops.append(_NOTIN)
            else:
                break
            self.next()
            items.append(self.binary(1))
        if not items:
            return x
        return self.fin(Compare(x, ops, items), a)

    def binary(self, level: int) -> Any:
        a = self.p
        x = self.factor()
        while self.v != "":
            n: int = _BINARY.get(self.v, 0)
            if n < level or n == 0:
                break
            op = _BINOPS[self.v]
            self.next()
            y = self.binary(n + 1)
            x = self.fin(BinOp(x, op, y), a)
        return x

    def factor(self) -> Any:
        a = self.p
        if self.v == "-" or self.v == "+" or self.v == "~":
            op = _UNARY[self.v]
            self.next()
            x = self.factor()
            return self.fin(UnaryOp(op, x), a)
        if self.v == "await":
            self.next()
            y = self.primary()
            x = self.fin(Await(y), a)
        else:
            x = self.primary()
        if self.v == "**":
            self.next()
            y = self.factor()
            return self.fin(BinOp(x, _BINOPS["**"], y), a)
        return x

    def primary(self) -> Any:
        a = self.p
        x = self.atom()
        while True:
            v = self.v
            if v == ".":
                self.next()
                nm = self.name()
                x = self.fin(Attribute(x, nm, _LOAD), a)
            elif v == "(":
                x = self.call(x, a)
            elif v == "[":
                self.next()
                i = self.index()
                self.expect("]")
                x = self.fin(Subscript(x, i, _LOAD), a)
            else:
                return x

    def index(self) -> Any:
        a = self.p
        x = self.slice_()
        if self.v != "," and not isinstance(x, Starred):
            return x
        items = [x]
        while self.v == ",":
            self.next()
            if self.v == "]":
                break
            items.append(self.slice_())
        return self.fin(Tuple(items, _LOAD), a)

    def slice_(self) -> Any:
        a = self.p
        lo = None
        hi = None
        step = None
        if self.v == "*":
            return self.star_item()
        if self.v != ":":
            lo = self.named()
            if self.v != ":":
                return lo
        self.next()
        if self.v != ":" and self.v != "]" and self.v != ",":
            hi = self.expr()
        if self.v == ":":
            self.next()
            if self.v != "]" and self.v != ",":
                step = self.expr()
        return self.fin(Slice(lo, hi, step), a)

    def call(self, f: Any, a: int) -> Any:
        args = []
        kws = []
        self.next()
        b = self.p - 1
        while self.v != ")":
            s = self.p
            if self.v == "*":
                self.next()
                x = self.expr()
                args.append(self.fin(Starred(x, _LOAD), s))
            elif self.v == "**":
                self.next()
                x = self.expr()
                kws.append(self.fin(keyword(None, x), s))
            elif self.k == _NAME and self.vals[s + 1] == "=":
                nm = self.texts[s]
                self.next()
                self.next()
                x = self.expr()
                kws.append(self.fin(keyword(nm, x), s))
            else:
                x = self.named()
                if self.v == "for" or self.v == "async":
                    gens = self.loops()
                    if self.v != ")" or args or kws:
                        raise self.fail_from("Generator expression must be parenthesized", s)
                    self.next()
                    args.append(self.fin(GeneratorExp(x, gens), b))
                    return self.fin(Call(f, args, kws), a)
                if kws:
                    raise self.fail_at("positional argument follows keyword argument" +
                                       (" unpacking" if kws[-1].arg is None else ""), self.p)
                args.append(x)
            if self.v == ",":
                self.next()
            elif self.v != ")":
                raise self.comma(s)
        self.next()
        return self.fin(Call(f, args, kws), a)

    def loops(self) -> list:
        out = []
        while self.v == "for" or self.v == "async":
            later = 0
            if self.v == "async":
                self.next()
                later = 1
            self.expect("for")
            t = self.targets()
            if self.v != "in":
                raise self.fail()
            self.next()
            it = self.or_()
            ifs = []
            while self.v == "if":
                self.next()
                ifs.append(self.or_named())
            out.append(comprehension(t, it, ifs, later))
        return out

    def or_named(self) -> Any:
        if self.k == _NAME and self.vals[self.p + 1] == ":=":
            return self.named()
        return self.or_()

    def targets(self) -> Any:
        """What stands between `for` and `in`."""
        a = self.p
        x = self.target()
        if self.v != ",":
            return x
        items = [x]
        while self.v == ",":
            self.next()
            if self.v == "in" or self.v == "=" or self.k == _NL:
                break
            items.append(self.target())
        return self.fin(Tuple(items, _STORE), a)

    def target(self) -> Any:
        a = self.p
        if self.v == "*":
            self.next()
            x = self.store(self.primary(), a + 1)
            return self.fin(Starred(x, _STORE), a)
        x = self.primary()
        return self.store(x, a)

    def store(self, x: Any, a: int) -> Any:
        return self.aim(x, _STORE, "assign to", a)

    def aim(self, x: Any, ctx: Any, what: str, a: int) -> Any:
        if isinstance(x, Name) or isinstance(x, Attribute) or isinstance(x, Subscript):
            x.ctx = ctx
        elif isinstance(x, Tuple) or isinstance(x, List):
            for y in x.elts:
                self.aim(y, ctx, what, a)
            x.ctx = ctx
        elif isinstance(x, Starred) and ctx is _STORE:
            self.aim(x.value, ctx, what, a)
            x.ctx = ctx
        else:
            p = self.p - 1
            e = self.fail_from("cannot " + what + " " + _named(x) + self.tail, a)
            if hasattr(x, "lineno"):
                e.lineno = x.lineno
                e.offset = x.col_offset + 1
                e.end_lineno = x.end_lineno
                e.end_offset = x.end_col_offset + 1
            raise e
        return x

    def lambda_(self) -> Any:
        a = self.p
        self.next()
        args = self.params(":", False)
        self.expect(":")
        x = self.expr()
        return self.fin(Lambda(args, x), a)

    def params(self, end: str, notes: bool) -> Any:
        pos = []
        plain = []
        only = []
        kwd = []
        dflt = []
        star = None
        kw = None
        stage = 0
        while self.v != end:
            a = self.p
            if kw is not None:
                raise self.fail("arguments cannot follow var-keyword argument")
            if self.v == "/":
                if stage > 0 or pos or not plain:
                    raise self.fail("at least one argument must precede /" if not plain else "/ may appear only once"
                                    if pos else "/ must be ahead of *")
                pos = plain
                plain = []
                self.next()
            elif self.v == "*":
                if stage > 0:
                    raise self.fail("* argument may appear only once")
                stage = 1
                self.next()
                if self.v != ",":
                    if self.v == end:
                        raise self.fail_at("named arguments must follow bare *" if notes else "named arguments must follow bare *", a)
                    star = self.param(notes, True)
                elif self.vals[self.p + 1] == end or self.vals[self.p + 1] == "**":
                    raise self.fail_at("named arguments must follow bare *", a)
            elif self.v == "**":
                self.next()
                kw = self.param(notes, False)
            else:
                x = self.param(notes, False)
                d = None
                if self.v == "=":
                    self.next()
                    d = self.expr()
                if stage == 1:
                    only.append(x)
                    kwd.append(d)
                else:
                    plain.append(x)
                    if d is not None:
                        dflt.append(d)
                    elif dflt:
                        raise self.fail_at("parameter without a default follows parameter with a default", a)
            if self.v == ",":
                self.next()
            elif self.v != end:
                raise self.fail()
        return arguments(pos, plain, star, only, kwd, kw, dflt)

    def param(self, notes: bool, star: bool) -> Any:
        a = self.p
        nm = self.name()
        note = None
        if notes and self.v == ":":
            self.next()
            note = self.star_item() if star else self.expr()
        return self.fin(arg(nm, note, None), a)

    def atom(self) -> Any:
        a = self.p
        k = self.k
        if k == _NAME:
            return self.fin_next(Name(self.texts[a], _LOAD), a)
        if k == _NUM:
            try:
                return self.fin_next(Constant(_number(self.texts[a]), None), a)
            except SyntaxError as e:
                raise self.fail_at(e.msg, a) from None
        if k == _STR or k == _FS:
            return self.strings()
        v = self.v
        if v == "(":
            return self.paren()
        if v == "[":
            return self.bracket()
        if v == "{":
            return self.brace()
        if v == "None":
            return self.fin_next(Constant(None, None), a)
        if v == "True":
            return self.fin_next(Constant(True, None), a)
        if v == "False":
            return self.fin_next(Constant(False, None), a)
        if v == "...":
            return self.fin_next(Constant(..., None), a)
        raise self.fail()

    def paren(self) -> Any:
        a = self.p
        self.next()
        if self.v == ")":
            return self.fin_next(Tuple([], _LOAD), a)
        if self.v == "yield":
            x = self.yield_()
            self.expect(")")
            return x
        x = self.star_named()
        if self.v == "for" or self.v == "async":
            gens = self.loops()
            self.expect(")")
            return self.fin(GeneratorExp(x, gens), a)
        if self.v == ",":
            items = [x]
            while self.v == ",":
                self.next()
                if self.v == ")":
                    break
                items.append(self.star_named())
            if self.v != ")":
                raise self.fail()
            return self.fin_next(Tuple(items, _LOAD), a)
        if self.v != ")":
            raise self.comma(a + 1)
        if isinstance(x, Starred):
            raise self.fail_at("cannot use starred expression here", a + 1)
        self.next()
        return x

    def bracket(self) -> Any:
        a = self.p
        self.next()
        items = []
        while self.v != "]":
            s = self.p
            x = self.star_named()
            if not items and (self.v == "for" or self.v == "async"):
                gens = self.loops()
                self.expect("]")
                return self.fin(ListComp(x, gens), a)
            items.append(x)
            if self.v == ",":
                self.next()
            elif self.v != "]":
                raise self.comma(s)
        self.next()
        return self.fin(List(items, _LOAD), a)

    def brace(self) -> Any:
        a = self.p
        self.next()
        if self.v == "}":
            return self.fin_next(Dict([], []), a)
        keys = []
        vals = []
        items = []
        while self.v != "}":
            s = self.p
            if self.v == "**":
                self.next()
                keys.append(None)
                vals.append(self.binary(1))
            else:
                x = self.star_named()
                if self.v == ":" and not items:
                    self.next()
                    y = self.expr()
                    if not keys and (self.v == "for" or self.v == "async"):
                        gens = self.loops()
                        self.expect("}")
                        return self.fin(DictComp(x, y, gens), a)
                    keys.append(x)
                    vals.append(y)
                elif keys:
                    raise self.fail("':' expected after dictionary key")
                else:
                    if not items and (self.v == "for" or self.v == "async"):
                        gens = self.loops()
                        self.expect("}")
                        return self.fin(SetComp(x, gens), a)
                    items.append(x)
            if self.v == ",":
                self.next()
            elif self.v != "}":
                raise self.comma(s)
        self.next()
        if items:
            return self.fin(Set(items), a)
        return self.fin(Dict(keys, vals), a)

    def yield_(self) -> Any:
        a = self.p
        self.next()
        if self.v == "from":
            self.next()
            x = self.expr()
            return self.fin(YieldFrom(x), a)
        if self.k == _NL or self.k == _EOF or (self.v != "" and self.v in _STOPS):
            return self.fin(Yield(None), a)
        x = self.star_list()
        return self.fin(Yield(x), a)

    # -- strings

    def literal(self, p: int) -> Any:
        """The value of the plain string token at p."""
        lx = self.lx
        prefix: str = lx.texts[p]
        a = lx.starts[p] + len(prefix)
        b = lx.ends[p]
        q = 3 if b - a >= 6 and lx.src[a] == lx.src[a + 1] and lx.src[a] == lx.src[a + 2] else 1
        s: str = lx.src[a + q:b - q].decode()
        if "\r" in s:
            s = s.replace("\r\n", "\n").replace("\r", "\n")
        try:
            if "b" in prefix:
                if not s.isascii():
                    raise SyntaxError("bytes can only contain ASCII literal characters")
                return (s if "r" in prefix else _escapes(s, False)).encode("latin-1")
            return s if "r" in prefix else _escapes(s, True)
        except SyntaxError as e:
            raise self.fail_at(e.msg, p) from None

    def strings(self) -> Any:
        a = self.p
        lx = self.lx
        n = a
        kind = ""
        while self.kinds[n] == _STR or self.kinds[n] == _FS:
            if self.kinds[n] == _FS:
                w = "t" if "t" in lx.texts[n] else "f"
                if kind != "" and kind != w and "t" in (kind, w):
                    raise self.fail_at("cannot mix t-string literals with string or bytes literals", a)
                kind = w
                depth = 1
                while depth > 0:
                    n += 1
                    if self.kinds[n] == _FS:
                        depth += 1
                    elif self.kinds[n] == _FE:
                        depth -= 1
            n += 1
        if kind == "":
            first = self.literal(a)
            if n > a + 1:
                parts = [first]
                for p in range(a + 1, n):
                    x = self.literal(p)
                    if isinstance(x, bytes) != isinstance(first, bytes):
                        raise self.fail_at("cannot mix bytes and nonbytes literals", a)
                    parts.append(x)
                first = b"".join(parts) if isinstance(first, bytes) else "".join(parts)
            self.back(n)
            return self.fin(Constant(first, "u" if "u" in lx.texts[a] else None), a)
        values = []
        while self.p < n:
            if self.k == _STR:
                p = self.p
                x = self.literal(p)
                if isinstance(x, bytes):
                    raise self.fail_at("cannot mix bytes and nonbytes literals", a)
                self.next()
                self.piece(values, x, p, "u" if "u" in lx.texts[p] else None)
            else:
                raw = "r" in lx.texts[self.p]
                self.next()
                while self.k != _FE:
                    if self.k == _FM:
                        self.middle(values, raw, False)
                    else:
                        self.field(values, raw, kind)
                self.next()
        self.back(n)
        if kind == "t":
            return self.fin(TemplateStr(values), a)
        return self.fin(JoinedStr(values), a)

    def piece(self, values: list, text: str, p: int, kind: Any) -> None:
        """Text joins the text before it."""
        if text == "":
            return
        if values and isinstance(values[-1], Constant):
            c = values[-1]
            c.value = c.value + text
            c.end_lineno = self.lx.elines[self.p - 1]
            c.end_col_offset = self.lx.ecols[self.p - 1]
        else:
            values.append(self.fin(Constant(text, kind), p))

    def middle(self, values: list, raw: bool, spec: bool) -> None:
        lx = self.lx
        p = self.p
        s: str = lx.src[lx.starts[p]:lx.ends[p]].decode()
        if not spec:
            s = s.replace("{{", "{").replace("}}", "}")
        if not raw:
            try:
                s = _escapes(s, True)
            except SyntaxError as e:
                raise self.fail_at(e.msg, p) from None
        self.next()
        self.piece(values, s, p, None)

    def field(self, values: list, raw: bool, kind: str) -> None:
        lx = self.lx
        a = self.p
        self.next()
        if self.v == "}" or self.v == "!" or self.v == ":":
            raise self.fail(kind + "-string: valid expression required before '" + self.v + "'")
        x = self.yield_() if self.v == "yield" else self.star_list()
        text = ""
        shown = False
        whole = lx.src[lx.ends[a]:lx.starts[self.p]].decode()
        if self.v == "=":
            shown = True
            self.next()
            text = lx.src[lx.ends[a]:lx.starts[self.p]].decode()
            last = self.p
        conv = -1
        if self.v == "!":
            self.next()
            c = self.texts[self.p]
            if c not in ("s", "r", "a"):
                raise self.fail(kind + "-string: invalid conversion character '" + c + "': expected 's', 'r', or 'a'")
            conv = ord(c)
            self.next()
        spec = None
        if self.v == ":":
            s = self.p
            self.next()
            parts = []
            while self.v != "}":
                if self.k == _FM:
                    self.middle(parts, raw, True)
                else:
                    self.field(parts, raw, "f")
            spec = self.fin(JoinedStr(parts), s)
        if self.v != "}":
            raise self.fail(kind + "-string: expecting '}'")
        self.next()
        if shown:
            if conv < 0 and spec is None:
                conv = 114
            if values and isinstance(values[-1], Constant):
                values[-1].value = values[-1].value + text
                c0 = values[-1]
            else:
                c0 = Constant(text, None)
                values.append(c0)
                c0.lineno = lx.lines[a]
                c0.col_offset = lx.ecols[a]
            c0.end_lineno = lx.lines[last]
            c0.end_col_offset = lx.cols[last]
        if kind == "t":
            values.append(self.fin(Interpolation(x, whole.rstrip(), conv, spec), a))
        else:
            values.append(self.fin(FormattedValue(x, conv, spec), a))

    # -- statements

    def module(self) -> list:
        out = []
        while self.k != _EOF:
            if self.k == _NL:
                self.next()
                continue
            self.statement(out)
        return out

    def block(self, what: str, a: int) -> list:
        if self.v != ":" and what[:6] == "'case'":
            raise self.fail()
        self.expect(":")
        out = []
        if self.k != _NL:
            self.simple(out)
            return out
        self.next()
        if self.k != _IN:
            lx = self.lx
            e = lx.fail("", lx.lines[self.p], lx.cols[self.p])
            raise IndentationError("expected an indented block after " + what + " on line " + str(lx.lines[a]),
                                   (lx.filename, e.lineno, e.offset, e.text, e.lineno, e.offset))
        self.next()
        while self.k != _OUT:
            if self.k == _EOF:
                break
            self.statement(out)
        self.next()
        return out

    def simple(self, out: list) -> None:
        while True:
            out.append(self.small())
            if self.v != ";":
                break
            self.next()
            if self.k == _NL:
                break
        if self.k != _NL:
            if self.k == _EOF:
                return
            raise self.fail()
        self.next()

    def statement(self, out: list) -> None:
        v = self.v
        a = self.p
        if self.k == _OP:
            if v == "if":
                out.append(self.if_())
                return
            if v == "def":
                out.append(self.def_(a, [], False))
                return
            if v == "for":
                out.append(self.for_(a, False))
                return
            if v == "while":
                self.next()
                t = self.named()
                body = self.block("'while' statement", a)
                other = self.else_()
                out.append(self.fin(While(t, body, other), a))
                return
            if v == "try":
                out.append(self.try_())
                return
            if v == "with":
                out.append(self.with_(a, False))
                return
            if v == "class":
                out.append(self.class_([]))
                return
            if v == "@":
                decs = []
                while self.v == "@":
                    self.next()
                    decs.append(self.named())
                    if self.k != _NL:
                        raise self.fail()
                    self.next()
                a = self.p
                if self.v == "class":
                    out.append(self.class_(decs))
                    return
                later = self.v == "async"
                if later:
                    self.next()
                if self.v != "def":
                    raise self.fail()
                out.append(self.def_(a, decs, later))
                return
            if v == "async":
                self.next()
                if self.v == "def":
                    out.append(self.def_(a, [], True))
                elif self.v == "for":
                    out.append(self.for_(a, True))
                elif self.v == "with":
                    out.append(self.with_(a, True))
                else:
                    raise self.fail()
                return
        elif self.k == _NAME and self.texts[a] == "match" and self.kinds[a + 1] != _NL:
            m = self.match_()
            if m is not None:
                out.append(m)
                return
        elif self.k == _IN:
            raise self.fail()
        self.simple(out)

    def else_(self) -> list:
        if self.v == "else":
            a = self.p
            self.next()
            return self.block("'else' statement", a)
        return []

    def if_(self) -> Any:
        a = self.p
        what = "'" + self.v + "' statement"
        self.next()
        t = self.named()
        body = self.block(what, a)
        other = [self.if_()] if self.v == "elif" else self.else_()
        return self.fin(If(t, body, other), a)

    def for_(self, a: int, later: bool) -> Any:
        self.next()
        t = self.targets()
        if self.v != "in":
            raise self.fail()
        self.next()
        it = self.star_list()
        body = self.block("'for' statement", a)
        other = self.else_()
        if later:
            return self.fin(AsyncFor(t, it, body, other, None), a)
        return self.fin(For(t, it, body, other, None), a)

    def try_(self) -> Any:
        a = self.p
        self.next()
        body = self.block("'try' statement", a)
        arms = []
        other = []
        final = []
        star = False
        while self.v == "except":
            b = self.p
            self.next()
            if self.v == "*":
                star = True
                self.next()
            t = None
            nm = None
            if self.v != ":":
                c = self.p
                t = self.expr()
                if self.v == ",":
                    items = [t]
                    while self.v == ",":
                        self.next()
                        if self.v == ":":
                            break
                        items.append(self.expr())
                    if self.v == "as":
                        raise self.fail_at("multiple exception types must be parenthesized when using 'as'", c)
                    t = self.fin(Tuple(items, _LOAD), c)
                if self.v == "as":
                    self.next()
                    nm = self.name()
            what = "'except*' statement" if star else "'except' statement"
            arms.append(self.fin(ExceptHandler(t, nm, self.block(what, b)), b))
        if arms:
            other = self.else_()
        if self.v == "finally":
            b = self.p
            self.next()
            final = self.block("'finally' statement", b)
        if not arms and not final:
            raise self.fail_at("expected 'except' or 'finally' block", self.p - 1)
        if star:
            return self.fin(TryStar(body, arms, other, final), a)
        return self.fin(Try(body, arms, other, final), a)

    def with_item(self) -> Any:
        x = self.expr()
        t = None
        if self.v == "as":
            self.next()
            t = self.target()
        return withitem(x, t)

    def with_(self, a: int, later: bool) -> Any:
        self.next()
        items = []
        if self.v == "(":
            p = self.p
            try:
                self.next()
                while self.v != ")":
                    items.append(self.with_item())
                    if self.v == ",":
                        self.next()
                    elif self.v != ")":
                        raise self.fail()
                self.next()
                if self.v != ":":
                    items = []
            except SyntaxError:
                items = []
            if not items:
                self.back(p)
        if not items:
            items.append(self.with_item())
            while self.v == ",":
                self.next()
                items.append(self.with_item())
        body = self.block("'with' statement", a)
        if later:
            return self.fin(AsyncWith(items, body, None), a)
        return self.fin(With(items, body, None), a)

    def type_params(self) -> list:
        out = []
        if self.v != "[":
            return out
        self.next()
        while self.v != "]":
            a = self.p
            star = self.v
            if star == "*" or star == "**":
                self.next()
            nm = self.name()
            bound = None
            dflt = None
            if star != "*" and star != "**" and self.v == ":":
                self.next()
                bound = self.expr()
            if self.v == "=":
                self.next()
                dflt = self.star_item() if star == "*" else self.expr()
            if star == "*":
                out.append(self.fin(TypeVarTuple(nm, dflt), a))
            elif star == "**":
                out.append(self.fin(ParamSpec(nm, dflt), a))
            else:
                out.append(self.fin(TypeVar(nm, bound, dflt), a))
            if self.v == ",":
                self.next()
            elif self.v != "]":
                raise self.fail()
        if not out:
            raise self.fail("Type parameter list cannot be empty")
        self.next()
        return out

    def def_(self, a: int, decs: list, later: bool) -> Any:
        d = self.p
        self.next()
        nm = self.name()
        tps = self.type_params()
        self.expect("(")
        args = self.params(")", True)
        self.next()
        ret = None
        if self.v == "->":
            self.next()
            ret = self.expr()
        body = self.block("function definition", d)
        if later:
            return self.fin(AsyncFunctionDef(nm, args, body, decs, ret, None, tps), a)
        return self.fin(FunctionDef(nm, args, body, decs, ret, None, tps), a)

    def class_(self, decs: list) -> Any:
        a = self.p
        self.next()
        nm = self.name()
        tps = self.type_params()
        bases = []
        kws = []
        if self.v == "(":
            c = self.call(None, a)
            bases = c.args
            kws = c.keywords
        body = self.block("class definition", a)
        return self.fin(ClassDef(nm, bases, kws, body, decs, tps), a)

    def dotted(self) -> str:
        nm = self.name()
        while self.v == ".":
            self.next()
            nm = nm + "." + self.name()
        return nm

    def aliases(self) -> list:
        out = []
        while True:
            a = self.p
            nm = self.name()
            as_ = None
            if self.v == "as":
                self.next()
                as_ = self.name()
            out.append(self.fin(alias(nm, as_), a))
            if self.v != ",":
                return out
            self.next()
            if self.v == ")":
                return out

    def small(self) -> Any:
        a = self.p
        v = self.v
        if v == "":
            if self.k == _NAME and self.texts[a] == "type" and self.kinds[a + 1] == _NAME and self.vals[a + 2] in ("=", "["):
                self.next()
                t = self.fin_next(Name(self.texts[a + 1], _STORE), a + 1)
                tps = self.type_params()
                self.expect("=")
                x = self.expr()
                return self.fin(TypeAlias(t, tps, x), a)
            return self.assign()
        if v == "return":
            self.next()
            x = None
            if self.k != _NL and self.v != ";" and self.k != _EOF:
                x = self.star_list()
            return self.fin(Return(x), a)
        if v == "pass":
            return self.fin_next(Pass(), a)
        if v == "break":
            return self.fin_next(Break(), a)
        if v == "continue":
            return self.fin_next(Continue(), a)
        if v == "raise":
            self.next()
            x = None
            y = None
            if self.k != _NL and self.v != ";" and self.k != _EOF:
                x = self.expr()
                if self.v == "from":
                    self.next()
                    y = self.expr()
            return self.fin(Raise(x, y), a)
        if v == "import":
            self.next()
            names = []
            if self.k == _NL:
                raise self.fail_at("Expected one or more names after 'import'", self.p)
            while True:
                b = self.p
                nm = self.dotted()
                as_ = None
                if self.v == "as":
                    self.next()
                    as_ = self.name()
                names.append(self.fin(alias(nm, as_), b))
                if self.v != ",":
                    break
                self.next()
            return self.fin(Import(names), a)
        if v == "from":
            self.next()
            level = 0
            while self.v == "." or self.v == "...":
                level += len(self.v)
                self.next()
            mod_ = None
            if self.v != "import" or level == 0:
                mod_ = self.dotted()
            if self.v != "import":
                raise self.fail()
            self.next()
            if self.v == "*":
                b = self.p
                names = [self.fin_next(alias("*", None), b)]
            elif self.v == "(":
                self.next()
                names = self.aliases()
                self.expect(")")
            else:
                if self.k == _NL:
                    raise self.fail_at("Expected one or more names after 'import'", self.p)
                names = self.aliases()
                if self.vals[self.p - 1] == ",":
                    raise self.fail("trailing comma not allowed without surrounding parentheses")
            return self.fin(ImportFrom(mod_, names, level), a)
        if v == "global" or v == "nonlocal":
            self.next()
            names = [self.name()]
            while self.v == ",":
                self.next()
                names.append(self.name())
            return self.fin(Global(names) if v == "global" else Nonlocal(names), a)
        if v == "assert":
            self.next()
            x = self.expr()
            y = None
            if self.v == ",":
                self.next()
                y = self.expr()
            return self.fin(Assert(x, y), a)
        if v == "del":
            self.next()
            items = []
            while True:
                b = self.p
                items.append(self.aim(self.primary(), _DEL, "delete", b))
                if self.v != ",":
                    break
                self.next()
                if self.k == _NL or self.v == ";":
                    break
            return self.fin(Delete(items), a)
        return self.assign()

    def assign(self) -> Any:
        a = self.p
        x = self.yield_() if self.v == "yield" else self.star_list()
        v = self.v
        if v == ":":
            simple = 1 if isinstance(x, Name) and self.vals[a] != "(" else 0
            if not (isinstance(x, Name) or isinstance(x, Attribute) or isinstance(x, Subscript)):
                kind = "tuple" if isinstance(x, Tuple) else "list" if isinstance(x, List) else ""
                raise self.fail_from("only single target (not " + kind + ") can be annotated" if kind != "" else
                                   "illegal target for annotation", a)
            x.ctx = _STORE
            self.next()
            note = self.expr()
            y = None
            if self.v == "=":
                self.next()
                y = self.yield_() if self.v == "yield" else self.star_list()
            return self.fin(AnnAssign(x, note, y, simple), a)
        if v == "=":
            targets = []
            y = x
            b = a
            while self.v == "=":
                self.assignable(y, b)
                targets.append(y)
                self.next()
                b = self.p
                y = self.yield_() if self.v == "yield" else self.star_list()
            return self.fin(Assign(targets, y, None), a)
        if v != "" and v in _AUGMENTED:
            if not (isinstance(x, Name) or isinstance(x, Attribute) or isinstance(x, Subscript)):
                raise self.fail_from("'" + _named(x) + "' is an illegal expression for augmented assignment", a)
            x.ctx = _STORE
            self.next()
            y = self.yield_() if self.v == "yield" else self.star_list()
            return self.fin(AugAssign(x, _BINOPS[_AUGMENTED[v]], y), a)
        if isinstance(x, Name) and x.id in ("print", "exec") and self.p == a + 1 and self.k in (_NAME, _STR, _NUM, _FS):
            self.star_list()
            raise self.fail_from("Missing parentheses in call to '" + x.id + "'. Did you mean " + x.id + "(...)?", a)
        return self.fin(Expr(x), a)

    def assignable(self, x: Any, a: int) -> None:
        if isinstance(x, Name) or isinstance(x, Attribute) or isinstance(x, Subscript):
            x.ctx = _STORE
        elif isinstance(x, Tuple) or isinstance(x, List) or isinstance(x, Starred):
            self.tail = " here. Maybe you meant '==' instead of '='?"
            self.store(x, a)
            self.tail = ""
        elif isinstance(x, Constant) and (x.value is None or isinstance(x.value, bool)):
            raise self.fail_from("cannot assign to " + str(x.value), a)
        else:
            raise self.fail_from("cannot assign to " + _named(x) + " here. Maybe you meant '==' instead of '='?", a)

    # -- match

    def match_(self) -> Any:
        a = self.p
        s = None
        try:
            self.next()
            b = self.p
            s = self.star_named()
            if self.v == ",":
                items = [s]
                while self.v == ",":
                    self.next()
                    if self.v == ":":
                        break
                    items.append(self.star_named())
                s = self.fin(Tuple(items, _LOAD), b)
            if self.v != ":" or self.kinds[self.p + 1] != _NL or self.kinds[self.p + 2] != _IN or self.texts[self.p + 3] != "case":
                s = None
        except SyntaxError:
            s = None
        if s is None:
            self.back(a)
            return None
        self.next()
        self.next()
        self.next()
        cases = []
        while self.k == _NAME and self.texts[self.p] == "case":
            c = self.p
            self.next()
            p = self.open_pattern()
            g = None
            if self.v == "if":
                self.next()
                g = self.named()
            cases.append(match_case(p, g, self.block("'case' statement", c)))
        if self.k != _OUT:
            raise self.fail()
        self.next()
        return self.fin(Match(s, cases), a)

    def open_pattern(self) -> Any:
        a = self.p
        x = self.star_pattern()
        if self.v != ",":
            if isinstance(x, MatchStar):
                raise self.fail()
            return x
        items = [x]
        while self.v == ",":
            self.next()
            if self.v == ":" or self.v == "if":
                break
            items.append(self.star_pattern())
        return self.fin(MatchSequence(items), a)

    def star_pattern(self) -> Any:
        if self.v == "*":
            a = self.p
            self.next()
            nm = self.name()
            return self.fin(MatchStar(None if nm == "_" else nm), a)
        return self.as_pattern()

    def as_pattern(self) -> Any:
        a = self.p
        x = self.closed_pattern()
        if self.v == "|":
            items = [x]
            while self.v == "|":
                self.next()
                items.append(self.closed_pattern())
            x = self.fin(MatchOr(items), a)
        if self.v == "as":
            self.next()
            if self.k == _NAME and self.texts[self.p] == "_":
                raise self.fail("cannot use '_' as a target")
            nm = self.name()
            x = self.fin(MatchAs(x, nm), a)
        return x

    def closed_pattern(self) -> Any:
        a = self.p
        v = self.v
        k = self.k
        if k == _NAME:
            nm = self.texts[a]
            self.next()
            if self.v != "." and self.v != "(":
                return self.fin(MatchAs(None, None if nm == "_" else nm), a)
            x = self.fin(Name(nm, _LOAD), a)
            while self.v == ".":
                self.next()
                nm = self.name()
                x = self.fin(Attribute(x, nm, _LOAD), a)
            if self.v != "(":
                return self.fin(MatchValue(x), a)
            self.next()
            items = []
            names = []
            vals = []
            while self.v != ")":
                if self.k == _NAME and self.vals[self.p + 1] == "=":
                    names.append(self.name())
                    self.next()
                    vals.append(self.as_pattern())
                else:
                    if names:
                        raise self.fail("positional patterns follow keyword patterns")
                    items.append(self.as_pattern())
                if self.v == ",":
                    self.next()
                elif self.v != ")":
                    raise self.fail()
            self.next()
            return self.fin(MatchClass(x, items, names, vals), a)
        if k == _NUM or v == "-":
            x = self.signed()
            if self.v == "+" or self.v == "-":
                op = _BINOPS[self.v]
                self.next()
                if self.k != _NUM:
                    raise self.fail()
                y = self.atom()
                x = self.fin(BinOp(x, op, y), a)
            return self.fin(MatchValue(x), a)
        if k == _STR or k == _FS:
            x = self.strings()
            if isinstance(x, JoinedStr):
                raise self.fail_at("patterns may only match literals and attribute lookups", a)
            return self.fin(MatchValue(x), a)
        if v == "None" or v == "True" or v == "False":
            self.next()
            return self.fin(MatchSingleton(None if v == "None" else v == "True"), a)
        if v == "(" or v == "[":
            end = ")" if v == "(" else "]"
            self.next()
            items = []
            comma = v == "["
            while self.v != end:
                items.append(self.star_pattern())
                if self.v == ",":
                    comma = True
                    self.next()
                elif self.v != end:
                    raise self.fail()
            self.next()
            if len(items) == 1 and not comma and not isinstance(items[0], MatchStar):
                return items[0]
            return self.fin(MatchSequence(items), a)
        if v == "{":
            self.next()
            keys = []
            vals = []
            rest = None
            while self.v != "}":
                if self.v == "**":
                    self.next()
                    rest = self.name()
                else:
                    b = self.p
                    if self.v == "-" or self.k == _NUM:
                        x = self.signed()
                        if self.v == "+" or self.v == "-":
                            op = _BINOPS[self.v]
                            self.next()
                            y = self.atom()
                            x = self.fin(BinOp(x, op, y), b)
                    elif self.k == _NAME:
                        nm = self.name()
                        x = self.fin(Name(nm, _LOAD), b)
                        while self.v == ".":
                            self.next()
                            nm = self.name()
                            x = self.fin(Attribute(x, nm, _LOAD), b)
                    else:
                        x = self.atom()
                    self.expect(":")
                    keys.append(x)
                    vals.append(self.as_pattern())
                if self.v == ",":
                    self.next()
                elif self.v != "}":
                    raise self.fail()
            self.next()
            return self.fin(MatchMapping(keys, vals, rest), a)
        raise self.fail()

    def signed(self) -> Any:
        a = self.p
        if self.v == "-":
            self.next()
            if self.k != _NUM:
                raise self.fail()
            x = self.atom()
            return self.fin(UnaryOp(_UNARY["-"], x), a)
        return self.atom()


_NAMED = {"Call": "function call", "Constant": "literal", "BinOp": "expression", "UnaryOp": "expression",
          "BoolOp": "expression", "Compare": "comparison", "Lambda": "lambda", "IfExp": "conditional expression",
          "Dict": "dict literal", "Set": "set display", "ListComp": "list comprehension", "SetComp": "set comprehension",
          "DictComp": "dict comprehension", "GeneratorExp": "generator expression", "Yield": "yield expression",
          "YieldFrom": "yield expression", "Await": "await expression", "JoinedStr": "f-string expression",
          "TemplateStr": "t-string expression", "FormattedValue": "f-string expression", "NamedExpr": "named expression",
          "Tuple": "tuple", "List": "list", "Starred": "starred", "Attribute": "attribute", "Subscript": "subscript",
          "Name": "name"}


def _named(x: Any) -> str:
    if isinstance(x, Constant):
        if x.value is None or isinstance(x.value, bool):
            return str(x.value)
        if x.value is ...:
            return "ellipsis"
    return _NAMED.get(type(x).__name__, "expression")


def parse(source: Any, filename: Any = "<unknown>", mode: str = "exec", *, type_comments: bool = False,
          feature_version: Any = None, optimize: int = -1) -> Any:
    if isinstance(source, AST):
        return source
    src: bytes = b""
    if isinstance(source, str):
        src = source.encode()
    else:
        src = bytes(source)
        if src[:3] == b"\xef\xbb\xbf":
            src = src[3:]
        else:
            import re
            for line in src.split(b"\n")[:2]:
                m = re.match(rb"^[ \t\f]*#.*?coding[:=][ \t]*([-\w.]+)", line)
                if m:
                    src = src.decode(m.group(1).decode()).encode()
                    break
    if b"\0" in src:
        raise SyntaxError("source code string cannot contain null bytes")
    if b"\r" in src:
        src = src.replace(b"\r\n", b"\n").replace(b"\r", b"\n")
    if mode == "eval":
        src = src.lstrip(b" \t")
    lx = _Lexer(src, str(filename))
    lx.run()
    ps = _Parser(lx)
    if mode == "eval":
        x = ps.star_list()
        while ps.k == _NL:
            ps.next()
        if ps.k != _EOF:
            raise ps.fail()
        return Expression(x)
    if mode == "single":
        return Interactive(ps.module())
    if mode != "exec":
        raise ValueError("compile() mode must be 'exec', 'eval', 'single' or 'func_type'")
    return Module(ps.module(), [])


# ---- looking at a tree -----------------------------------------------------

def iter_fields(node: Any) -> Any:
    for f in node._fields:
        if hasattr(node, f):
            yield f, getattr(node, f)


def iter_child_nodes(node: Any) -> Any:
    for f in node._fields:
        x = getattr(node, f, None)
        if isinstance(x, AST):
            yield x
        elif isinstance(x, list):
            for y in x:
                if isinstance(y, AST):
                    yield y


def walk(node: Any) -> Any:
    todo = [node]
    i = 0
    while i < len(todo):
        n = todo[i]
        i += 1
        if i > 1000:
            del todo[:i]
            i = 0
        for x in iter_child_nodes(n):
            todo.append(x)
        yield n


class NodeVisitor:
    def visit(self, node: Any) -> Any:
        f: Any = getattr(self, "visit_" + type(node).__name__, None)
        if f is None:
            return self.generic_visit(node)
        return f(node)

    def generic_visit(self, node: Any) -> Any:
        for f in node._fields:
            x = getattr(node, f, None)
            if isinstance(x, list):
                for y in x:
                    if isinstance(y, AST):
                        self.visit(y)
            elif isinstance(x, AST):
                self.visit(x)
        return None


class NodeTransformer(NodeVisitor):
    def generic_visit(self, node: Any) -> Any:
        for f in node._fields:
            x = getattr(node, f, None)
            if isinstance(x, list):
                new = []
                for y in x:
                    if isinstance(y, AST):
                        z = self.visit(y)
                        if z is None:
                            continue
                        if not isinstance(z, AST):
                            new.extend(z)
                            continue
                        new.append(z)
                    else:
                        new.append(y)
                x[:] = new
            elif isinstance(x, AST):
                z = self.visit(x)
                setattr(node, f, z)
        return node


def dump(node: Any, annotate_fields: bool = True, include_attributes: bool = False, *, indent: Any = None,
         show_empty: bool = False) -> str:
    if not isinstance(node, AST):
        raise TypeError("expected AST, got " + repr(type(node).__name__))
    if isinstance(indent, int):
        indent = " " * indent
    out = []
    _dump(node, annotate_fields, include_attributes, indent, show_empty, 0, out)
    return "".join(out)


def _dump(v: Any, names: bool, places: bool, indent: Any, empty: bool, level: int, out: list) -> bool:
    """Is what was written to `out` simple?"""
    if isinstance(v, AST):
        args = []
        labels = []
        held = []
        kw = names
        for f in v._fields:
            if not hasattr(v, f):
                kw = True
                continue
            x = getattr(v, f)
            if x is None and f in v._optional:
                kw = True
                continue
            if not empty and isinstance(x, list) and len(x) == 0:
                if not kw:
                    held.append(x)
                continue
            if not kw and held:
                for y in held:
                    args.append(y)
                    labels.append("")
                held = []
            args.append(x)
            labels.append(f + "=" if kw else "")
        if places:
            for f in v._attributes:
                x = getattr(v, f, None)
                if x is not None:
                    args.append(x)
                    labels.append(f + "=")
        name = type(v).__name__
        if not args:
            out.append(name + "()")
            return True
        out.append(name + "(")
        if indent is None:
            for i in range(len(args)):
                out.append(", " + labels[i] if i > 0 else labels[i])
                _dump(args[i], names, places, indent, empty, level, out)
            out.append(")")
            return False
        parts = []
        plain = len(args) <= 3
        for i in range(len(args)):
            sub = [labels[i]]
            if not _dump(args[i], names, places, indent, empty, level + 1, sub):
                plain = False
            parts.append("".join(sub))
        if plain:
            out.append(", ".join(parts) + ")")
        else:
            pad = "\n" + indent * (level + 1)
            out.append(pad + ("," + pad).join(parts) + ")")
        return plain and False
    if isinstance(v, list):
        if not v:
            out.append("[]")
            return True
        pad = "" if indent is None else "\n" + indent * (level + 1)
        gap = ", " if indent is None else "," + pad
        out.append("[" + pad)
        for i in range(len(v)):
            if i > 0:
                out.append(gap)
            _dump(v[i], names, places, indent, empty, level + 1, out)
        out.append("]")
        return False
    out.append(repr(v))
    return True


def compare(a: Any, b: Any, /, *, compare_attributes: bool = False) -> bool:
    if isinstance(a, AST):
        if type(a) is not type(b):
            return False
        for f in a._fields:
            if not compare(getattr(a, f, None), getattr(b, f, None), compare_attributes=compare_attributes):
                return False
        if compare_attributes:
            for f in a._attributes:
                if getattr(a, f, None) != getattr(b, f, None):
                    return False
        return True
    if isinstance(a, list):
        if not isinstance(b, list) or len(a) != len(b):
            return False
        for i in range(len(a)):
            if not compare(a[i], b[i], compare_attributes=compare_attributes):
                return False
        return True
    return type(a) is type(b) and a == b


# ---- places ----------------------------------------------------------------

def copy_location(new_node: Any, old_node: Any) -> Any:
    for f in ("lineno", "col_offset", "end_lineno", "end_col_offset"):
        if f in old_node._attributes and f in new_node._attributes:
            x = getattr(old_node, f, None)
            if x is not None or f[:4] == "end_":
                setattr(new_node, f, x)
    return new_node


def fix_missing_locations(node: Any) -> Any:
    _settle(node, 1, 0, 1, 0)
    return node


def _settle(node: Any, line: Any, col: Any, eline: Any, ecol: Any) -> None:
    if node._attributes:
        if hasattr(node, "lineno"):
            line = node.lineno
        else:
            node.lineno = line
        if getattr(node, "end_lineno", None) is None:
            node.end_lineno = eline
        else:
            eline = node.end_lineno
        if hasattr(node, "col_offset"):
            col = node.col_offset
        else:
            node.col_offset = col
        if getattr(node, "end_col_offset", None) is None:
            node.end_col_offset = ecol
        else:
            ecol = node.end_col_offset
    for x in iter_child_nodes(node):
        _settle(x, line, col, eline, ecol)


def increment_lineno(node: Any, n: int = 1) -> Any:
    for x in walk(node):
        if isinstance(x, TypeIgnore):
            x.lineno = getattr(x, "lineno", 0) + n
        elif x._attributes:
            x.lineno = getattr(x, "lineno", 0) + n
            e = getattr(x, "end_lineno", 0)
            if e is not None:
                x.end_lineno = e + n
    return node


def get_source_segment(source: str, node: Any, *, padded: bool = False) -> Any:
    try:
        if node.end_lineno is None or node.end_col_offset is None:
            return None
        a = node.lineno - 1
        b = node.end_lineno - 1
        ca = node.col_offset
        cb = node.end_col_offset
    except AttributeError:
        return None
    lines = source.replace("\r\n", "\n").replace("\r", "\n").split("\n") if "\r" in source else source.split("\n")
    if a == b:
        return lines[a].encode()[ca:cb].decode()
    pad = ""
    if padded:
        pad = "".join([c if c in "\f\t" else " " for c in lines[a].encode()[:ca].decode()])
    first = pad + lines[a].encode()[ca:].decode()
    return "\n".join([first] + lines[a + 1:b] + [lines[b].encode()[:cb].decode()])


def get_docstring(node: Any, clean: bool = True) -> Any:
    if not (isinstance(node, AsyncFunctionDef) or isinstance(node, FunctionDef) or isinstance(node, ClassDef) or
            isinstance(node, Module)):
        raise TypeError("'" + type(node).__name__ + "' can't have docstrings")
    if not (node.body and isinstance(node.body[0], Expr)):
        return None
    c = node.body[0].value
    if not (isinstance(c, Constant) and isinstance(c.value, str)):
        return None
    text: str = c.value
    if not clean:
        return text
    lines = text.expandtabs().split("\n")
    margin = -1
    for ln in lines[1:]:
        rest = len(ln.lstrip(" "))
        if rest and (margin < 0 or len(ln) - rest < margin):
            margin = len(ln) - rest
    out = [lines[0].lstrip(" ")]
    for ln in lines[1:]:
        out.append(ln[margin:] if margin > 0 else ln)
    while out and not out[-1]:
        out.pop()
    while out and not out[0]:
        out.pop(0)
    return "\n".join(out)


def literal_eval(node_or_string: Any) -> Any:
    x = node_or_string
    if isinstance(x, str):
        x = parse(x.lstrip(" \t"), mode="eval")
    if isinstance(x, Expression):
        x = x.body
    return _literal(x)


def _malformed(x: Any) -> Any:
    line = getattr(x, "lineno", None)
    return ValueError("malformed node or string" + (" on line " + str(line) if line else "") + ": " + repr(x))


def _digits(x: Any) -> Any:
    if isinstance(x, Constant) and type(x.value) in (int, float, complex):
        return x.value
    raise _malformed(x)


def _signed(x: Any) -> Any:
    if isinstance(x, UnaryOp) and (isinstance(x.op, UAdd) or isinstance(x.op, USub)):
        v = _digits(x.operand)
        return +v if isinstance(x.op, UAdd) else -v
    return _digits(x)


def _literal(x: Any) -> Any:
    if isinstance(x, Constant):
        return x.value
    if isinstance(x, Tuple):
        return tuple([_literal(y) for y in x.elts])
    if isinstance(x, List):
        return [_literal(y) for y in x.elts]
    if isinstance(x, Set):
        return set([_literal(y) for y in x.elts])
    if isinstance(x, Call) and isinstance(x.func, Name) and x.func.id == "set" and not x.args and not x.keywords:
        return set()
    if isinstance(x, Dict):
        if len(x.keys) != len(x.values):
            raise _malformed(x)
        out = {}
        for i in range(len(x.keys)):
            out[_literal(x.keys[i])] = _literal(x.values[i])
        return out
    if isinstance(x, BinOp) and (isinstance(x.op, Add) or isinstance(x.op, Sub)):
        a = _signed(x.left)
        b = _digits(x.right)
        if type(a) in (int, float) and type(b) is complex:
            return a + b if isinstance(x.op, Add) else a - b
    return _signed(x)


# ---- and back to source ----------------------------------------------------

_BINTEXT = {"BitOr": ("|", 9), "BitXor": ("^", 10), "BitAnd": ("&", 11), "LShift": ("<<", 12), "RShift": (">>", 12),
            "Add": ("+", 13), "Sub": ("-", 13), "Mult": ("*", 14), "Div": ("/", 14), "FloorDiv": ("//", 14),
            "Mod": ("%", 14), "MatMult": ("@", 14), "Pow": ("**", 16)}
_CMPTEXT = {"Eq": "==", "NotEq": "!=", "Lt": "<", "LtE": "<=", "Gt": ">", "GtE": ">=", "Is": "is", "IsNot": "is not",
            "In": "in", "NotIn": "not in"}
_P_NAMED = 1
_P_TUPLE = 2
_P_YIELD = 3
_P_TEST = 4
_P_OR = 5
_P_AND = 6
_P_NOT = 7
_P_CMP = 8
_P_EXPR = 9
_P_FACTOR = 15
_P_POWER = 16
_P_AWAIT = 17
_P_ATOM = 18


class _Writer:
    def __init__(self) -> None:
        self.out: list = []
        self.level: int = 0

    def line(self, s: str) -> None:
        self.out.append("\n" + "    " * self.level + s)

    def add(self, s: str) -> None:
        self.out.append(s)

    # -- statements

    def suite(self, body: list) -> None:
        self.out.append(":")
        self.level += 1
        for x in body:
            self.stmt(x)
        self.level -= 1

    def documented(self, body: list) -> list:
        """Writes the docstring; the rest of the body."""
        if body and isinstance(body[0], Expr):
            c = body[0].value
            if isinstance(c, Constant) and isinstance(c.value, str):
                self.line(_doc_text(c.value))
                return body[1:]
        return body

    def doc_suite(self, body: list) -> None:
        self.out.append(":")
        self.level += 1
        for x in self.documented(body):
            self.stmt(x)
        self.level -= 1

    def stmt(self, x: Any) -> None:
        e = self.expr
        name = type(x).__name__
        if name == "Expr":
            self.line(e(x.value, _P_YIELD))
        elif name == "Assign":
            self.line("".join([self.goal(t) + " = " for t in x.targets]) + e(x.value, 0))
        elif name == "AugAssign":
            self.line(e(x.target, 0) + " " + _BINTEXT[type(x.op).__name__][0] + "= " + e(x.value, 0))
        elif name == "AnnAssign":
            t = e(x.target, 0)
            if not x.simple and isinstance(x.target, Name):
                t = "(" + t + ")"
            self.line(t + ": " + e(x.annotation, 0) + (" = " + e(x.value, 0) if x.value is not None else ""))
        elif name == "Return":
            self.line("return" + (" " + e(x.value, _P_TEST) if x.value is not None else ""))
        elif name == "If":
            word = "if "
            while True:
                self.line(word + e(x.test, 0))
                self.suite(x.body)
                if len(x.orelse) == 1 and isinstance(x.orelse[0], If):
                    x = x.orelse[0]
                    word = "elif "
                    continue
                break
            self.other("else", x.orelse)
        elif name == "FunctionDef" or name == "AsyncFunctionDef":
            self.add("\n")
            for d in x.decorator_list:
                self.line("@" + e(d, 0))
            self.line(("async def " if name[0] == "A" else "def ") + x.name + self.type_params(x.type_params) + "(" +
                      self.params(x.args) + ")" + (" -> " + e(x.returns, 0) if x.returns is not None else ""))
            self.doc_suite(x.body)
        elif name == "ClassDef":
            self.add("\n")
            for d in x.decorator_list:
                self.line("@" + e(d, 0))
            args = [e(b, 0) for b in x.bases] + [self.expr(k, 0) for k in x.keywords]
            self.line("class " + x.name + self.type_params(x.type_params) + ("(" + ", ".join(args) + ")" if args else ""))
            self.doc_suite(x.body)
        elif name == "For" or name == "AsyncFor":
            self.line(("async for " if name[0] == "A" else "for ") + self.goal(x.target) + " in " + e(x.iter, 0))
            self.suite(x.body)
            self.other("else", x.orelse)
        elif name == "While":
            self.line("while " + e(x.test, 0))
            self.suite(x.body)
            self.other("else", x.orelse)
        elif name == "With" or name == "AsyncWith":
            self.line(("async with " if name[0] == "A" else "with ") + ", ".join([self.with_item(i) for i in x.items]))
            self.suite(x.body)
        elif name == "Try" or name == "TryStar":
            self.line("try")
            self.suite(x.body)
            for h in x.handlers:
                self.line(("except*" if name == "TryStar" else "except") +
                          (" " + e(h.type, 0) if h.type is not None else "") + (" as " + h.name if h.name else ""))
                self.suite(h.body)
            self.other("else", x.orelse)
            self.other("finally", x.finalbody)
        elif name == "Raise":
            self.line("raise" + (" " + e(x.exc, 0) if x.exc is not None else "") +
                      (" from " + e(x.cause, 0) if x.cause is not None else ""))
        elif name == "Import":
            self.line("import " + self.names(x.names))
        elif name == "ImportFrom":
            self.line("from " + "." * (x.level or 0) + (x.module or "") + " import " + self.names(x.names))
        elif name == "Global" or name == "Nonlocal":
            self.line(name.lower() + " " + ", ".join(x.names))
        elif name == "Assert":
            self.line("assert " + e(x.test, 0) + (", " + e(x.msg, 0) if x.msg is not None else ""))
        elif name == "Delete":
            self.line("del " + ", ".join([e(t, 0) for t in x.targets]))
        elif name == "Match":
            self.line("match " + e(x.subject, 0))
            self.add(":")
            self.level += 1
            for c in x.cases:
                self.line("case " + self.pattern(c.pattern, 0) + (" if " + e(c.guard, 0) if c.guard is not None else ""))
                self.suite(c.body)
            self.level -= 1
        elif name == "TypeAlias":
            self.line("type " + e(x.name, 0) + self.type_params(x.type_params) + " = " + e(x.value, 0))
        elif name == "Pass" or name == "Break" or name == "Continue":
            self.line(name.lower())
        else:
            self.line(e(x, 0))

    def other(self, word: str, body: list) -> None:
        if body:
            self.line(word)
            self.suite(body)

    def names(self, items: list) -> str:
        return ", ".join([a.name + (" as " + a.asname if a.asname else "") for a in items])

    def with_item(self, i: Any) -> str:
        return self.expr(i.context_expr, 0) + (" as " + self.expr(i.optional_vars, 0) if i.optional_vars is not None else "")

    def goal(self, x: Any) -> str:
        """A target: its tuple goes without parentheses."""
        if isinstance(x, Tuple) and x.elts:
            return self.bare(x)
        return self.expr(x, 0)

    def bare(self, x: Any) -> str:
        return ", ".join([self.expr(y, _P_TEST) for y in x.elts]) + ("," if len(x.elts) == 1 else "")

    def type_params(self, items: list) -> str:
        if not items:
            return ""
        out = []
        for t in items:
            s = ("*" if isinstance(t, TypeVarTuple) else "**" if isinstance(t, ParamSpec) else "") + t.name
            if isinstance(t, TypeVar) and t.bound is not None:
                s = s + ": " + self.expr(t.bound, 0)
            if t.default_value is not None:
                s = s + " = " + self.expr(t.default_value, 0)
            out.append(s)
        return "[" + ", ".join(out) + "]"

    def param(self, a: Any) -> str:
        return a.arg + (": " + self.expr(a.annotation, 0) if a.annotation is not None else "")

    def params(self, a: Any) -> str:
        out = []
        every = a.posonlyargs + a.args
        k = len(every) - len(a.defaults)
        for i in range(len(every)):
            s = self.param(every[i])
            if i >= k:
                s = s + "=" + self.expr(a.defaults[i - k], 0)
            out.append(s)
            if i + 1 == len(a.posonlyargs):
                out.append("/")
        if a.vararg is not None or a.kwonlyargs:
            out.append("*" + (self.param(a.vararg) if a.vararg is not None else ""))
        for i in range(len(a.kwonlyargs)):
            d = a.kw_defaults[i]
            out.append(self.param(a.kwonlyargs[i]) + ("=" + self.expr(d, 0) if d is not None else ""))
        if a.kwarg is not None:
            out.append("**" + self.param(a.kwarg))
        return ", ".join(out)

    # -- expressions: the text of x where an operator that binds as tight as `p` is next to it

    def expr(self, x: Any, p: int) -> str:
        name = type(x).__name__
        if name == "Name":
            return x.id
        if name == "Constant":
            if isinstance(x.value, tuple):
                return _const_text(x.value)
            return ("u" if x.kind == "u" else "") + _const_text(x.value)
        if name == "Attribute":
            s = self.expr(x.value, _P_ATOM)
            if isinstance(x.value, Constant) and type(x.value.value) is int:
                s = s + " "
            return s + "." + x.attr
        if name == "Call":
            args = [self.expr(a, 0) for a in x.args] + [self.expr(k, 0) for k in x.keywords]
            return self.expr(x.func, _P_ATOM) + "(" + ", ".join(args) + ")"
        if name == "keyword":
            return ("**" if x.arg is None else x.arg + "=") + self.expr(x.value, 0)
        if name == "Subscript":
            if isinstance(x.slice, Tuple) and x.slice.elts:
                i = ", ".join([self.expr(y, 0) for y in x.slice.elts]) + ("," if len(x.slice.elts) == 1 else "")
            else:
                i = self.expr(x.slice, 0)
            return self.expr(x.value, _P_ATOM) + "[" + i + "]"
        if name == "BinOp":
            op, n = _BINTEXT[type(x.op).__name__]
            r = n + 1
            l = n
            if n == _P_POWER:
                l = n + 1
                r = n
            return _wrap(self.expr(x.left, l) + " " + op + " " + self.expr(x.right, r), p > n)
        if name == "Compare":
            s = self.expr(x.left, _P_CMP + 1)
            for i in range(len(x.ops)):
                s = s + " " + _CMPTEXT[type(x.ops[i]).__name__] + " " + self.expr(x.comparators[i], _P_CMP + 1)
            return _wrap(s, p > _P_CMP)
        if name == "BoolOp":
            n = _P_AND if isinstance(x.op, And) else _P_OR
            parts = []
            k = n
            for y in x.values:
                k += 1
                parts.append(self.expr(y, k))
            return _wrap((" and " if n == _P_AND else " or ").join(parts), p > n)
        if name == "UnaryOp":
            if isinstance(x.op, Not):
                return _wrap("not " + self.expr(x.operand, _P_NOT), p > _P_NOT)
            s = "-" if isinstance(x.op, USub) else "+" if isinstance(x.op, UAdd) else "~"
            return _wrap(s + self.expr(x.operand, _P_FACTOR), p > _P_FACTOR)
        if name == "Tuple":
            return "(" + ", ".join([self.expr(y, 0) for y in x.elts]) + ("," if len(x.elts) == 1 else "") + ")"
        if name == "List":
            return "[" + ", ".join([self.expr(y, 0) for y in x.elts]) + "]"
        if name == "Set":
            return "{" + ", ".join([self.expr(y, 0) for y in x.elts]) + "}" if x.elts else "{*()}"
        if name == "Dict":
            out = []
            for i in range(len(x.keys)):
                if x.keys[i] is None:
                    out.append("**" + self.expr(x.values[i], _P_EXPR))
                else:
                    out.append(self.expr(x.keys[i], 0) + ": " + self.expr(x.values[i], 0))
            return "{" + ", ".join(out) + "}"
        if name == "Starred":
            return "*" + self.expr(x.value, _P_EXPR)
        if name == "Slice":
            return ((self.expr(x.lower, 0) if x.lower is not None else "") + ":" +
                    (self.expr(x.upper, 0) if x.upper is not None else "") +
                    (":" + self.expr(x.step, 0) if x.step is not None else ""))
        if name == "IfExp":
            return _wrap(self.expr(x.body, _P_TEST + 1) + " if " + self.expr(x.test, _P_TEST + 1) + " else " +
                         self.expr(x.orelse, _P_TEST), p > _P_TEST)
        if name == "Lambda":
            a = self.params(x.args)
            return _wrap("lambda" + (" " + a if a else "") + ": " + self.expr(x.body, _P_TEST), p > _P_TEST)
        if name == "NamedExpr":
            return _wrap(self.expr(x.target, _P_ATOM) + " := " + self.expr(x.value, _P_ATOM), p > _P_NAMED or p == 0)
        if name == "Await":
            return _wrap("await " + self.expr(x.value, _P_ATOM), p > _P_AWAIT)
        if name == "Yield":
            return _wrap("yield" + (" " + self.expr(x.value, _P_ATOM) if x.value is not None else ""), p == 0 or p > _P_YIELD)
        if name == "YieldFrom":
            return _wrap("yield from " + self.expr(x.value, _P_ATOM), p == 0 or p > _P_YIELD)
        if name == "ListComp":
            return "[" + self.expr(x.elt, 0) + self.loops(x.generators) + "]"
        if name == "SetComp":
            return "{" + self.expr(x.elt, 0) + self.loops(x.generators) + "}"
        if name == "GeneratorExp":
            return "(" + self.expr(x.elt, 0) + self.loops(x.generators) + ")"
        if name == "DictComp":
            return "{" + self.expr(x.key, 0) + ": " + self.expr(x.value, 0) + self.loops(x.generators) + "}"
        if name == "JoinedStr" or name == "TemplateStr":
            return self.fstring(x, "t" if name[0] == "T" else "f")
        if isinstance(x, pattern):
            return self.pattern(x, p)
        if name == "Expression":
            return self.expr(x.body, 0)
        w = _Writer()
        if isinstance(x, stmt) or isinstance(x, mod):
            w.tree(x)
            return "".join(w.out).lstrip("\n")
        if name == "arguments":
            return self.params(x)
        if name == "arg":
            return self.param(x)
        if name == "alias":
            return self.names([x])
        if name == "withitem":
            return self.with_item(x)
        if name == "comprehension":
            return self.loops([x])
        return ""

    def loops(self, gens: list) -> str:
        s = ""
        for g in gens:
            s = (s + (" async for " if g.is_async else " for ") + self.goal(g.target) + " in " + self.expr(g.iter, _P_TEST + 1) +
                 "".join([" if " + self.expr(c, _P_TEST + 1) for c in g.ifs]))
        return s

    def pattern(self, x: Any, p: int) -> str:
        name = type(x).__name__
        if name == "MatchValue":
            return self.expr(x.value, 0)
        if name == "MatchSingleton":
            return repr(x.value)
        if name == "MatchStar":
            return "*" + (x.name or "_")
        if name == "MatchSequence":
            return "[" + ", ".join([self.pattern(y, 0) for y in x.patterns]) + "]"
        if name == "MatchMapping":
            out = [self.expr(x.keys[i], 0) + ": " + self.pattern(x.patterns[i], 0) for i in range(len(x.keys))]
            if x.rest is not None:
                out.append("**" + x.rest)
            return "{" + ", ".join(out) + "}"
        if name == "MatchClass":
            out = [self.pattern(y, 0) for y in x.patterns]
            for i in range(len(x.kwd_attrs)):
                out.append(x.kwd_attrs[i] + "=" + self.pattern(x.kwd_patterns[i], 0))
            return self.expr(x.cls, _P_ATOM) + "(" + ", ".join(out) + ")"
        if name == "MatchAs":
            if x.pattern is None:
                return x.name or "_"
            return _wrap(self.pattern(x.pattern, _P_EXPR) + " as " + x.name, p > _P_TEST)
        if name == "MatchOr":
            return _wrap(" | ".join([self.pattern(y, _P_EXPR + 1) for y in x.patterns]), p > _P_EXPR)
        return ""

    # -- f-strings

    def fstring(self, x: Any, letter: str) -> str:
        parts = []              # (text, is it a field)
        self.pieces(x, parts, False)
        quotes = ["'", '"', '"""', "'''"]
        low = False             # does some text need a backslash
        for s, field in parts:
            if not field and ("\\" in s or "\n" in s or not s.isprintable()):
                low = True
        out = []
        for s, field in parts:
            if field:
                out.append(s)
                left = [q for q in quotes if q not in s and (len(q) == 3 or "\n" not in s)]
                if left:
                    quotes = left
                continue
            t, quotes = _escaped(s, quotes, low)
            out.append(t)
        body = "".join(out)
        q = quotes[0]
        return letter + q + body + q

    def pieces(self, x: Any, parts: list, spec: bool) -> None:
        for v in x.values:
            if isinstance(v, Constant):
                s: str = v.value
                parts.append((s.replace("{", "{{").replace("}", "}}"), False))
            elif isinstance(v, JoinedStr):
                self.pieces(v, parts, spec)
            else:
                parts.append((self.replaced(v), True))

    def replaced(self, v: Any) -> str:
        s = v.str if isinstance(v, Interpolation) else self.expr(v.value, _P_TEST + 1)
        if s[:1] == "{":
            s = " " + s
        s = "{" + s
        if v.conversion is not None and v.conversion != -1:
            s = s + "!" + chr(v.conversion)
        if v.format_spec is not None:
            s = s + ":"
            for y in v.format_spec.values:
                if isinstance(y, Constant):
                    s = s + y.value.replace("\\", "\\\\").replace("'", "\\'").replace("\"", "\\\"").replace("\n", "\\n")
                else:
                    s = s + self.replaced(y)
        return s + "}"

    def tree(self, x: Any) -> None:
        if isinstance(x, Module):
            for y in self.documented(x.body):
                self.stmt(y)
        elif isinstance(x, Interactive):
            for y in x.body:
                self.stmt(y)
        elif isinstance(x, stmt):
            self.stmt(x)
        elif isinstance(x, list):
            for y in x:
                self.tree(y)
        else:
            self.add(self.expr(x, 0))


def _wrap(s: str, yes: bool) -> str:
    return "(" + s + ")" if yes else s


def _const_text(v: Any) -> str:
    if v is ...:
        return "..."
    if isinstance(v, tuple):
        return "(" + ", ".join([_const_text(y) for y in v]) + ("," if len(v) == 1 else "") + ")"
    if isinstance(v, float) or isinstance(v, complex):
        return repr(v).replace("inf", "1e309").replace("nan", "(1e309-1e309)")
    return repr(v)


def _escaped(s: str, quotes: list, low: bool) -> Any:
    out = []
    for c in s:
        if c == "\n" or c == "\t":
            out.append(c if not low else "\\n" if c == "\n" else "\\t")
        elif c == "\\" or not c.isprintable():
            out.append(repr(c)[1:-1])
        else:
            out.append(c)
    t = "".join(out)
    left = [q for q in quotes if q not in t]
    if not left:
        r = repr(s)
        q = r[0] if r[0] in quotes else quotes[0]
        return t.replace(q[0], "\\" + q[0]), [q]
    if t and t[-1] in ("'", '"'):
        k = [q for q in left if q[0] != t[-1]]
        if k:
            left = k
    return t, left


def _doc_text(s: str) -> str:
    out = []
    for c in s:
        if c == "\n" or c == "\t" or (c.isprintable() and c != "\\"):
            out.append(c)
        else:
            out.append(repr(c)[1:-1])
    t = "".join(out)
    q = '"""'
    if q in t or t[-1:] == '"':
        if "'''" not in t and t[-1:] != "'":
            q = "'''"
        else:
            t = t.replace('"""', '\\"""')
            if t[-1:] == '"':
                t = t[:-1] + '\\"'
    return q + t + q


def unparse(ast_obj: Any) -> str:
    w = _Writer()
    w.tree(ast_obj)
    return "".join(w.out).lstrip("\n")
