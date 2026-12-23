---
summary: "`(Q **)e` with Q an array typedef carried no pointee shape, so `*(*(Q **) e)` loaded the array's first element as its address instead of decaying. libuv's queue.h (typedef void *QUEUE[2]; QUEUE_PREV_NEXT nests two such casts) lost queue elements in QUEUE_INSERT_TAIL; cmake's configure spun in uv__io_poll (execute_process)."
type: bug
track: C
status: done
created: 2026-12-23
found-by: claude-dupwt (cmake built by pxx; bisected to libuv core.c uv__io_start)
tags: [cfront, pointer-to-array, cmake, libuv]
---
# A cast to a pointer to a pointer to an array has no shape

Fixed: the cast lands in a hidden `Q **t` declared as the declaration
`Q **pp` is (cparser.inc, cast arm), and CPtrToArrShapeSym looks through the
`(t = e, t)` comma (ir.inc). Test test/c_cast_to_pointer_to_pointer_to_array_typedef.c.
