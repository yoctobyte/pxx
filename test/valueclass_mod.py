class Tag(str):
    def show(self):
        return "<" + self + ">"
def make(x):
    return Tag(x)
def root(x):
    return x ** 0.5
