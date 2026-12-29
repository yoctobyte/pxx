def it(w):
    from py_subm import encoder
    m = encoder.mm(w, reserve=False)
    encoder.addp(m, w)
    return m
