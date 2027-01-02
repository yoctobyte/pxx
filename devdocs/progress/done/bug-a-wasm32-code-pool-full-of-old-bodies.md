---
summary: "wasm32: a C program with <math.h> or <stdlib.h> stopped with `wasm: code pool full` at 36 KB of code: the old bytes of resumed bodies were never reclaimed"
type: bug
prio: 60
track: A
status: done
---
# The wasm code pool fills with old bodies

WasmBodyResume copies a body out and WasmBodyEnd appends it again, so the initialiser body, resumed for each static
object, left a copy per object. The name and locals pools were compacted when full, the code pool was not. Found before
landing: new static objects in crtl's stdlib.c pushed every `<math.h>` program over 8 MB. Test:
`c_the_rest_of_c99_math` on wasm32.
