---
prio: 80
type: bug
status: done
track: A
---

# crtl: <stdlib.h> then <stdio.h> left SEEK_CUR undefined

Regression of c26bedd0e0, reported by the pxx session (three libarchive units
of cmake). A macro defined while an implementation is pulled in is hidden until
the program includes the header that owns it. SEEK_CUR is defined by <stdio.h>
and by <unistd.h>: the second definition took the ownership from the first, so
including <stdio.h> revealed nothing. After <stdlib.h>, <unistd.h> also lost
F_OK, R_OK, W_OK and X_OK, and <termios.h> lost TIOCGWINSZ and four more.

A redefinition now links the macro to its earlier owner too, and a definition
in a skipped group links it to the header holding the group (cpreproc.inc,
CPStampMacro and the `define` directive).

Test: c_crtl_headers_after_an_impl_pull.
