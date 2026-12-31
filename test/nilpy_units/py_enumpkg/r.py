import py_enumpkg.enum
class R(py_enumpkg.enum.IntEnum):
    A = 1
    @classmethod
    def pre(cls): return "T"
