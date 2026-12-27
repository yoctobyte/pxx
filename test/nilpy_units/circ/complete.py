from .core import Cmd, Opt
from .plat import key
def complete(cmd: Cmd) -> list:
    names = [p.name for p in cmd.params]
    return [cmd.parse(), names, isinstance(cmd.params[0], Opt), Opt("new").full(), key()]
