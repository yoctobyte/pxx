# A class statement inside a def that reads a local bound again later is refused
# by name: its methods hold the value of the construction. The others work:
# test_nilpy_a_class_inside_a_def, test_nilpy_a_class_in_a_def_that_reads_its_names.
# feature-n-a-class-statement-inside-a-def-is-refused
def make(n):
    class P:
        def get(self):
            return n
    p = P()
    n = n + 1
    return p
print(make(3).get())
