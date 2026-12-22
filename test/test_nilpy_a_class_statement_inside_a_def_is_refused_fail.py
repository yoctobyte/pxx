# A class statement inside a def that reads one of the def's locals is refused by
# name (it said "expected expression"). One that does not is hoisted:
# test_nilpy_a_class_inside_a_def.
# feature-n-a-class-statement-inside-a-def-is-refused
def make(n):
    class P:
        def get(self):
            return n
    return P()
print(make(3).get())
