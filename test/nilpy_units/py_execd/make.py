def source():
    from .rt import exported
    return "from py_execd.rt import " + ", ".join(exported) + "\ndef root(xs, missing=missing):\n    yield shout('n')\n    yield str(Loop(xs).length)\n    yield Tag(missing)\n"


def run(xs):
    ns = {}
    exec(compile(source(), "<made>", "exec"), ns)
    return list(ns["root"](xs))
