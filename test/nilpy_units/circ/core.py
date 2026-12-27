import typing as t
from .errs import FileErr
if t.TYPE_CHECKING:
    from .deco import HelpOpt
class Param:
    kind = "param"
    def __init__(self, name: str): self.name = name; self.seen = 0
    def add(self, into: list) -> None: raise NotImplementedError()
    def full(self): return f"{self.kind}:{self.name}"
class Opt(Param):
    kind = "opt"
    def __init__(self, name, multiple=False):
        super().__init__(name)
        self.multiple = multiple
    def add(self, into): into.append(self.full())
class Cmd:
    def __init__(self, params: t.Optional[t.List[Param]] = None): self.params = params or []
    def help_option(self) -> t.Optional["HelpOpt"]:
        from .deco import HelpOpt
        return HelpOpt("help")
    def parse(self) -> t.List[str]:
        got: t.List[str] = []
        for p in [*self.params, self.help_option()]: p.add(got)
        return got
    def complete(self):
        from .complete import complete
        return complete(self)
