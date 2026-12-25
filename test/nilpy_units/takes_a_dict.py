def kt(d: dict):
    return list(d.keys()), d.get("a"), len(d)

def add(xs: list, v):
    xs.append(v)
    return xs

def plain(d: dict, xs: list):
    d["n"] = 1
    xs.append(3)
    return sorted(d.items()), xs
