---
prio: 60
type: bug
status: done
---
# x86-64 C ABI: a small packed struct with an unaligned field is of class MEMORY

`struct __attribute__((packed)) { char c; double d; }` was passed and returned
in registers; psABI 3.2.3 puts it on the stack, and returns it through a hidden
pointer. pxx agreed with itself only. Test:
test/c_x86_64_stack_floats_and_packed_structs.c.
