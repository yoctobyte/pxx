/* SPDX-License-Identifier: Zlib */
/*
 * C runtime: <sys/prctl.h> -- prctl(2) and the operations the corpus issues.
 *
 * NOT THE WHOLE REGISTRY, on purpose. prctl's first argument is an open-ended
 * enumeration the kernel keeps extending, and a crtl header that tried to
 * mirror all of it would be wrong the week after it was written. What is here
 * is what busybox asks for -- the process name, the no-new-privs bit, the
 * capability bounding set and the ambient set -- plus the values those
 * operations need for their own arguments.
 *
 * prctl IS VARIADIC, as in glibc: `int prctl(int option, ...)`, and the
 * body reads four longs after the option, which is what glibc's wrapper
 * hands the kernel. Callers pass however many the option needs: dropbear's
 * svr-main.c calls prctl(PR_SET_NAME, name, 0, 0), four arguments. This
 * header used to declare five FIXED longs, on the theory that a variadic
 * declaration "would buy nothing a caller can see". On x86-64 the short call
 * compiled with no diagnostic. On aarch64, i386 and arm32 the call
 * marshalling counts arguments against the prototype and refused it.
 *
 * Found attempting busybox on i386: libbb/vfork_daemon_rexec.c (PR_SET_NAME)
 * and util-linux/setpriv.c (the capability and no-new-privs operations).
 * feature-c-corpus-busybox-i386-the-second-architecture
 */
#ifndef _CRTL_SYS_PRCTL_H
#define _CRTL_SYS_PRCTL_H

#define PR_SET_PDEATHSIG        1
#define PR_GET_PDEATHSIG        2
#define PR_GET_DUMPABLE         3
#define PR_SET_DUMPABLE         4
#define PR_SET_NAME            15
#define PR_GET_NAME            16
#define PR_GET_KEEPCAPS         7
#define PR_SET_KEEPCAPS         8
#define PR_SET_MM              35
#define PR_SET_MM_START_CODE    1
#define PR_SET_MM_END_CODE      2
#define PR_SET_MM_START_DATA    3
#define PR_SET_MM_END_DATA      4
#define PR_SET_MM_START_STACK   5
#define PR_SET_MM_START_BRK     6
#define PR_SET_MM_BRK           7
#define PR_SET_MM_ARG_START     8
#define PR_SET_MM_ARG_END       9
#define PR_SET_MM_ENV_START    10
#define PR_SET_MM_ENV_END      11
#define PR_SET_MM_AUXV         12
#define PR_SET_MM_EXE_FILE     13
#define PR_SET_MM_MAP          14
#define PR_SET_MM_MAP_SIZE     15
#define PR_GET_SECCOMP         21
#define PR_SET_SECCOMP         22
#define PR_CAPBSET_READ        23
#define PR_CAPBSET_DROP        24
#define PR_GET_SECUREBITS      27
#define PR_SET_SECUREBITS      28
#define PR_SET_TIMERSLACK      29
#define PR_GET_TIMERSLACK      30
#define PR_SET_CHILD_SUBREAPER 36
#define PR_GET_CHILD_SUBREAPER 37
#define PR_SET_NO_NEW_PRIVS    38
#define PR_GET_NO_NEW_PRIVS    39

/* The ambient capability set: one option with a sub-command in arg2. */
#define PR_CAP_AMBIENT            47
#define PR_CAP_AMBIENT_IS_SET      1
#define PR_CAP_AMBIENT_RAISE       2
#define PR_CAP_AMBIENT_LOWER       3
#define PR_CAP_AMBIENT_CLEAR_ALL   4

int prctl(int option, ...);


/* The remaining top-level prctl options, with the kernel's numbers
   (linux/prctl.h). Rainyday's captest needs PR_GET_TID_ADDRESS.
   umbrella-rainyday-user-unit-tests-built-by-pxx */
#define PR_GET_ENDIAN                  19
#define PR_GET_FPEMU                   9
#define PR_GET_FPEXC                   11
#define PR_GET_FP_MODE                 46
#define PR_GET_IO_FLUSHER              58
#define PR_GET_MDWE                    66
#define PR_GET_MEMORY_MERGE            68
#define PR_GET_SPECULATION_CTRL        52
#define PR_GET_TAGGED_ADDR_CTRL        56
#define PR_GET_THP_DISABLE             42
#define PR_GET_TID_ADDRESS             40
#define PR_GET_TIMING                  13
#define PR_GET_TSC                     25
#define PR_GET_UNALIGN                 5
#define PR_MCE_KILL                    33
#define PR_MCE_KILL_GET                34
#define PR_SCHED_CORE                  62
#define PR_SET_ENDIAN                  20
#define PR_SET_FPEMU                   10
#define PR_SET_FPEXC                   12
#define PR_SET_FP_MODE                 45
#define PR_SET_IO_FLUSHER              57
#define PR_SET_MDWE                    65
#define PR_SET_MEMORY_MERGE            67
#define PR_SET_SPECULATION_CTRL        53
#define PR_SET_SYSCALL_USER_DISPATCH   59
#define PR_SET_TAGGED_ADDR_CTRL        55
#define PR_SET_THP_DISABLE             41
#define PR_SET_TIMING                  14
#define PR_SET_TSC                     26
#define PR_SET_UNALIGN                 6
#define PR_TASK_PERF_EVENTS_DISABLE    31
#define PR_TASK_PERF_EVENTS_ENABLE     32
#define PR_SVE_SET_VL                  50
#define PR_SVE_GET_VL                  51
#define PR_SET_PTRACER                 0x59616d61
#define PR_SET_VMA                     0x53564d41
#define PR_GET_AUXV                    0x41555856

#endif
