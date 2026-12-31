class Q:
    def nsum(self, t, p):
        return t(p)

    def go(ctx, zeros=None, *more, k0=1):
        total = [0]

        def term(k):
            def inner(j):
                return j * k0
            total[0] += 1
            return zeros(k) + inner(k + 1)
        if not zeros:
            zeros = lambda n: n * 2
        r = ctx.nsum(term, 3) + ctx.base
        return r, total, [term(i) for i in range(3)], len(more)

    def gen(self, n):
        def pick(x):
            return x % 2
        for i in range(n):
            if pick(i):
                yield i


class R:
    def deep(self, xs):
        class Local:
            def m(self):
                return sum(xs)
        return Local().m()
