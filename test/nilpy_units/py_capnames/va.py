from py_capnames.sb import base
class Any:
    def __init__(self, *v): self.v = v
    def tell(self): return ('Any', self.v)
class All:
    def __init__(self, *v): self.v = v
    def tell(self): return ('All', self.v)
class Len:
    def __init__(self, *v): self.v = v
    def tell(self): return ('Len', self.v)
class Str:
    def __init__(self, *v): self.v = v
    def tell(self): return ('Str', self.v)
class Repr:
    def __init__(self, *v): self.v = v
    def tell(self): return ('Repr', self.v)
class Int:
    def __init__(self, *v): self.v = v
    def tell(self): return ('Int', self.v)
class Float:
    def __init__(self, *v): self.v = v
    def tell(self): return ('Float', self.v)
class Bool:
    def __init__(self, *v): self.v = v
    def tell(self): return ('Bool', self.v)
class Zip:
    def __init__(self, *v): self.v = v
    def tell(self): return ('Zip', self.v)
class List:
    def __init__(self, *v): self.v = v
    def tell(self): return ('List', self.v)
class Set:
    def __init__(self, *v): self.v = v
    def tell(self): return ('Set', self.v)
class Dict:
    def __init__(self, *v): self.v = v
    def tell(self): return ('Dict', self.v)
class Sum:
    def __init__(self, *v): self.v = v
    def tell(self): return ('Sum', self.v)
class Max:
    def __init__(self, *v): self.v = v
    def tell(self): return ('Max', self.v)
class Min:
    def __init__(self, *v): self.v = v
    def tell(self): return ('Min', self.v)
class Next:
    def __init__(self, *v): self.v = v
    def tell(self): return ('Next', self.v)
class Abs:
    def __init__(self, *v): self.v = v
    def tell(self): return ('Abs', self.v)
class Enumerate:
    def __init__(self, *v): self.v = v
    def tell(self): return ('Enumerate', self.v)
class Sorted:
    def __init__(self, *v): self.v = v
    def tell(self): return ('Sorted', self.v)
class Tuple:
    def __init__(self, *v): self.v = v
    def tell(self): return ('Tuple', self.v)
class Bytes:
    def __init__(self, *v): self.v = v
    def tell(self): return ('Bytes', self.v)
class Object:
    def __init__(self, *v): self.v = v
    def tell(self): return ('Object', self.v)
class Format:
    def __init__(self, *v): self.v = v
    def tell(self): return ('Format', self.v)
class Chr:
    def __init__(self, *v): self.v = v
    def tell(self): return ('Chr', self.v)
class Ord:
    def __init__(self, *v): self.v = v
    def tell(self): return ('Ord', self.v)
class Copy:
    def __init__(self, *v): self.v = v
    def tell(self): return ('Copy', self.v)
class Length:
    def __init__(self, *v): self.v = v
    def tell(self): return ('Length', self.v)
class Pos:
    def __init__(self, *v): self.v = v
    def tell(self): return ('Pos', self.v)


# six says it is a package this way
if globals().get("__spec__") is not None:
    __spec__.submodule_search_locations = []
