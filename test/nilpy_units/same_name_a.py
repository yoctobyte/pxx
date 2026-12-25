def fetch(name=None, mode="r", fileobj=None, **kwargs):
    import same_name_b
    if mode == "b": return same_name_b.fetch(name, mode)
    return ("a", name, mode, fileobj, kwargs)
