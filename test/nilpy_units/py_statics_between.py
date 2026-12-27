from py_statics_below import Mid as Base
class Low(Base):
    @classmethod
    def make(cls, p, *more): return ("Low", p, more, cls.__name__)
