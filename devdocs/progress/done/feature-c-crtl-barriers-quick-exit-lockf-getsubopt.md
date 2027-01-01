---
summary: "crtl gains pthread_barrier_*, quick_exit/at_quick_exit, lockf, getsubopt, a64l/l64a, gcvt, canonicalize_file_name, ffsl/ffsll, sighold and kin, psignal, sigandset/sigorset, wmempcpy, nextup/nextdown, gamma, drem, significand"
type: feature
prio: 30
track: C
status: done
---
# C library functions that were missing

All of them were refused loudly before. Compared with glibc. Tests:
`c_getsubopt_lockf_quick_exit_and_kin`, `c_pthread_barriers` (with --threadsafe).

Still missing: ecvt/fcvt, strfry, Bessel functions, aio, wordexp, fopencookie, getw/putw,
execvpe, pthread_tryjoin_np and the network database lookups.
