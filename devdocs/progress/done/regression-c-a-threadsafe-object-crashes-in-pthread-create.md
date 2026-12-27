---
summary: "C objects built with --emit-obj --threadsafe crashed in pthread_create"
type: bug
prio: 80
track: C
---

Since 03d580de43 every --threadsafe compile had a thread-local area. An object has no entry stub that sets gs, so the new thread read its creator block through gs = 0. Objects get no such area again. Tests: c_obj_thread_a, c_link_elf_tls, c_link_thread_local_objects, c_thread_local_function_pointer_object. Found and traced by seven, run 59.
