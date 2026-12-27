from . import RT, base, cm, AU


def both():
    return RT.__name__, base.Base(4).v, cm.urlencode({"k": 1}), AU.__name__
