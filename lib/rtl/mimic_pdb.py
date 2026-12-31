# Python's pdb by name only: there is no debugger to start.


def set_trace(*, header=None):
    raise RuntimeError("pdb is not available: this program is compiled")


def post_mortem(t=None):
    raise RuntimeError("pdb is not available: this program is compiled")


pm = post_mortem
