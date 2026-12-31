class Ctx:
    pass


class A:
    def __init__(self):
        self.a = 1


class B:
    def b(self):
        return "b"


class Std(Ctx, A, B):
    def __init__(ctx):
        A.__init__(ctx)
        B.__init__(ctx)
        ctx.s = 2


