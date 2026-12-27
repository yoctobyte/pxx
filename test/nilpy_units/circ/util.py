def shout(s): return s.upper() + "!"
def op(n):
    from .errs import FileErr
    if n == "": raise FileErr(n)
    raise FileErr(n, hint="h")
def many():
    from .errs import (fmt, add as plus,
                       gen, LIMIT, names)
    names.append("n2")
    return fmt("a", "b", sep="+", k=1), plus(1), plus(b=5, a=1), list(gen(3)), LIMIT, names
class Tool:
    def node(self, v):
        from circ.errs import Node
        n = Node(v)
        n.v += 1
        return n
    def check(self, x):
        from .errs import Node, ClickErr
        return isinstance(x, Node), isinstance(x, ClickErr), issubclass(ClickErr, Exception)
    def catch(self):
        from .errs import ClickErr
        try: op("f")
        except ClickErr as e: return type(e).__name__, e.message, e.code
    def inner(self):
        def deep():
            from .errs import add
            return add(40)
        return deep()
where = __name__
