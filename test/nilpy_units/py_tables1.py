class BR:
    table = {}
    @classmethod
    def add(cls, k):
        if not 'table' in cls.__dict__: cls.table = cls.table.copy()
        cls.table[k] = 1
class RS(BR): pass
RS.add("x")
