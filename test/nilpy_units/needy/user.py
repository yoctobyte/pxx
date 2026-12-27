try:
    from .plain import show
except ImportError:
    show = None


def picture(x):
    try:
        from .drawing import draw
    except ImportError as e:
        raise ValueError("needs drawing") from e
    return draw(x)
