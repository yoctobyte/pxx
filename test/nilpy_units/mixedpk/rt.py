from mixedpk.cm import urlencode
from .base import Base
class RT(Base):
    def rt(self): return urlencode({"r": self.v})
