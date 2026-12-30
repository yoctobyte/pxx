class classproperty:
    def __init__(self, func): self.im_func = func
    def __get__(self, obj, cls): return self.im_func(cls)
class either:
    "bound to the object, or to the class"
    def __init__(self, func): self.func = func
    def __get__(self, obj, cls):
        if obj is None: obj = cls
        return self.func.__get__(obj)
class ro(property):
    def __get__(self, instance, owner): return super(ro, self).__get__(owner)
    def __set__(self, instance, value): raise RuntimeError("read only")
class Own(property):
    def __init__(self, fget=None, classval=None):
        self.classval = classval
        property.__init__(self, fget=fget)
    def __get__(self, obj, type=None):
        if obj is None: return self.classval
        return property.__get__(self, obj, type)
