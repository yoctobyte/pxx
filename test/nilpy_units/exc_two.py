class error(Exception):
    pass


def fail():
    raise error("e2")
