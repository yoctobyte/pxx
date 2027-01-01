try:
    from .speedups import apply_mask
    FAST = True
except ImportError:
    FAST = False

    def apply_mask(data, mask):
        return bytes(c ^ mask[i % 4] for i, c in enumerate(data))
try:
    from .nowhere import other
except ImportError:
    other = None
