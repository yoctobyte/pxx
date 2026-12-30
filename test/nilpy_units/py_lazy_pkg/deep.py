import nosuch.thing


def f(x: nosuch.thing.T) -> int:
    try:
        return nosuch.thing.g(x)
    except nosuch.thing.Err:
        return 2
