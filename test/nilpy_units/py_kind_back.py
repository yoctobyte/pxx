import py_kind_core as core


class Child(core.Base):
    @property
    def kind(self):
        return "child"


class Parent:
    def __new__(cls, *a):
        o = object.__new__(cls)
        o.a = a
        return o
