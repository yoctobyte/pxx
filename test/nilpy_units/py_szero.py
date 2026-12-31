from py_sfuncs import defun, static


@defun
def zero(ctx, n, info=False):
    return ctx.one + n, info


@static
def stat(ctx, n):
    return ctx.one * n
