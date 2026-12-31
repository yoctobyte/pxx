class PyM:
    def __init__(ctx):
        ctx._pr = [53, "n"]
        ctx.other = 1

    def default(ctx):
        ctx._prec = ctx._pr[0] = 53
        ctx._dps = 15

    def _set_prec(ctx, n):
        ctx._prec = ctx._pr[0] = max(1, int(n))
        ctx._dps = n // 3

    prec = property(lambda ctx: ctx._prec, _set_prec)
    dps = property(lambda ctx: ctx._dps)
