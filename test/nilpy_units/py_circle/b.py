from .a import (count as many,
                missing)


class U:
    def f(self, v):
        if v is not missing:
            return "given", many
        return "left out", many
