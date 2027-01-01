# type() of every iterator and generator is one class

- **Type:** feature, Nil Python
- **Opened:** 2027-01-01

    print(type(c.gen), type(iter([1])), type(c.gen) == type(iter([1])))
    # CPython: <class 'generator'> <class 'list_iterator'> False
    # here:    <class 'builtins.TPyIter'> <class 'builtins.TPyIter'> True

and isinstance(iter([1]), types.GeneratorType) is True. `type(x).__name__` in one
expression is right (pytype_name_v asks the instance); the class itself is TPyIter's.
No library has needed it yet.
