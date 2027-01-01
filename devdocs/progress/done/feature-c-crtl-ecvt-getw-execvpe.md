---
summary: "crtl lacked ecvt, fcvt, scalb, setbuffer, getw, putw, fcloseall, ctermid, getwd, execvpe, timelocal and dysize"
type: feature
prio: 20
track: C
status: done
---
# crtl: ecvt, getw, execvpe and kin

As glibc, except that `ecvt(999.96, 3)` gives the 3 digits asked for; glibc writes `1000`.

Test: `c_ecvt_getw_execvpe_and_kin`. Still missing: on_exit, sigset, sigpause, the Bessel
functions, wordexp, fopencookie, open_wmemstream, aio, the `_l` functions.
