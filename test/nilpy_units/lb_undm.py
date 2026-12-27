def f(x):
    if x: return missing_name % 3
    return 1
def g(x):
    if x: return other_missing(x, 3).foo
    return 2
class A:
    def m(self, tofile):
        tofile.write('a = %r\n' % start_addr)
def loc():
    start_addr = 3
    return start_addr
