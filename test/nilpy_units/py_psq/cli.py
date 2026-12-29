import py_psq
def main(s):
    "doc"
    return py_psq.form.up(s) + py_psq.fmt("x") + py_psq.__version__ + py_psq.form.LOW
def ver():
    import py_psq
    return py_psq.__version__
def ver2():
    import py_psq as cool
    return cool.fmt("v")
