/* SPDX-License-Identifier: Zlib */
#ifndef PXX_CRTL_UNISTD_H
#define PXX_CRTL_UNISTD_H 1

#include <stddef.h>
#include <sys/types.h>

/* The POSIX edition this <unistd.h> answers to, as glibc's does. Programs
   test it to pick their POSIX code over pre-POSIX fallbacks: GNU make without
   it took the BSD sigblock()/sigsetmask() path, which crtl does not have. */
#define _POSIX_VERSION 200809L

#define STDIN_FILENO 0
#define STDOUT_FILENO 1
#define STDERR_FILENO 2
#include <sys/_confname.h>   /* _SC_*, _PC_*, _CS_* */

/* lseek's whence (POSIX: <unistd.h>, and <stdio.h>/<fcntl.h> too; the same
   spelling in each, so the repeats are harmless). It was only in <stdio.h>,
   so wlroots' `lseek(fd, 0, SEEK_END)` under <unistd.h> alone failed.
   SEEK_DATA/SEEK_HOLE: Linux 3.1. feature-crtl-wlroots-gaps */
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
#define SEEK_DATA 3
#define SEEK_HOLE 4

/* access(2) mode bits (POSIX <unistd.h>). Match the Linux kernel values so a
   real access() syscall interprets them; without these sqlite's access(path,
   F_OK) silently passed mode 0 (== F_OK, so it happened to work). */
#define F_OK 0
#define X_OK 1
#define W_OK 2
#define R_OK 4

/* POSIX declares the environment here. It is defined in unistd.c and filled
   before main by __pxx_run_initializers, which the C entry stub calls with the
   initial stack pointer (feature-c-entry-stub-must-run-initializers-for-environ).

   A SHARED LIBRARY has no initial stack to read -- at DT_INIT time the stack
   pointer is inside ld.so -- so the .so init thunk calls __pxx_set_environ with
   the envp the loader passes it instead. Declared here because the compiler
   emits the call and must find the row.
   bug-a-c-a-shared-library-never-runs-its-initialisation */
extern char **environ;
void __pxx_set_environ(char **envp);
/* The init thunk of an OBJECT or a .so (x86-64, aarch64): called with the
   (argc, argv, envp) the loader hands every initialiser, it fills environ and
   program_invocation_name/_short_name, which only the entry stub of a pxx
   PROGRAM set before (util-linux printed "(null) from util-linux"). */
void __pxx_set_main_args(int argc, char **argv, char **envp);

int close(int fd);
/* closefrom: close every descriptor >= lowfd (glibc 2.34, the BSDs).
   close_range(2) when the kernel has it (5.9+), else one close per slot up to
   the descriptor limit. dhcpcd calls it before it daemonises. */
void closefrom(int lowfd);
ssize_t read(int fd, void *buf, size_t count);
ssize_t write(int fd, const void *buf, size_t count);
off_t lseek(int fd, off_t offset, int whence);
ssize_t pread(int fd, void *buf, size_t count, off_t offset);
ssize_t pwrite(int fd, const void *buf, size_t count, off_t offset);
/* LFS64: a 64-bit offset on every target (off_t is 32 bits on ILP32). */
off64_t lseek64(int fd, off64_t offset, int whence);
ssize_t pread64(int fd, void *buf, size_t count, off64_t offset);
ssize_t pwrite64(int fd, const void *buf, size_t count, off64_t offset);
/* The program break. pxx's heap is mmap-backed, so these move a break
   nothing else uses. ENOSYS where the target has no brk. */
int brk(void *addr);
void *sbrk(long increment);
/* GNU: argv[0] and its basename, set before main (glibc declares them in
   <errno.h>; both headers are fine). */
extern char *program_invocation_name;
extern char *program_invocation_short_name;
#ifndef _POSIX_VDISABLE
#define _POSIX_VDISABLE '\0'   /* disables a termios special character */
#endif
int fsync(int fd);
/* fdatasync: the data only. NOT an alias for fsync -- see src/unistd.c. It is
   PAL_ERR_UNSUPPORTED on esp and wasi (no data-only primitive there) and on
   xtensa-linux (its syscall number was never measured, and a guessed one is
   worse than a refusal). */
int fdatasync(int fd);
void sync(void);

/* setsid(2) returns the new session id; getgroups(2) with size 0 returns the
   count without touching the list. */
int setsid(void);
int getgroups(int size, gid_t list[]);
/* getsid(2): pid 0 means the caller. */
pid_t getsid(pid_t pid);

/* setpgid/getpgid: pid 0 means the caller, and for setpgid a pgid of 0 means
   "the pid's own value", so setpgid(0, 0) makes the caller a group leader.
   setpgrp() is the BSD spelling of exactly that call and is not a second
   mechanism -- POSIX's setpgrp() takes no arguments and returns 0/-1, which is
   the form busybox's crond uses. */
int setpgid(pid_t pid, pid_t pgid);
pid_t getpgid(pid_t pid);
/* getpgrp(): the caller's process group, getpgid(0); it cannot fail. hush. */
pid_t getpgrp(void);
int setpgrp(void);

/* alarm(2): schedule SIGALRM in `seconds', and return the seconds REMAINING on
   any alarm it replaced -- 0 when none was pending. A part-second left rounds
   UP to 1, because 0 is already spoken for. alarm(0) cancels. */
unsigned int alarm(unsigned int seconds);
/* ualarm(3): alarm in microseconds over setitimer, with an interval; returns
   the old timer's remaining microseconds. */
useconds_t ualarm(useconds_t usecs, useconds_t interval);
/* gethostname/sethostname. gethostname READS uname(2)'s nodename rather than
   issuing its own syscall -- they are the same string, and Linux's gethostname
   is a libc function over uname on every architecture that dropped the legacy
   call. TRUNCATION IS AN ERROR (ENAMETOOLONG), not a short answer: a truncated
   hostname is a plausible different host. */
int gethostname(char *name, size_t len);

/* gethostid(3). glibc's answer is NOT a machine serial number and never was:
   it reads /etc/hostid when that file exists, and otherwise resolves the
   hostname and returns the address with its halves SWAPPED,
   `(s_addr << 16) | (s_addr >> 16)'. On a box whose /etc/hosts maps its own
   name to 127.0.1.1 that is 0x007f0101 -- which is what glibc prints here, and
   what busybox's `hostid' applet must print for the two builds to agree.

   The resolution is /etc/hosts only. There is no DNS in crtl, and the whole
   point of this call is a local identifier, so a name that is not in
   /etc/hosts gives 0 -- the same 0 glibc gives when it cannot resolve. */
long gethostid(void);
/* sethostname(2): root only; EPERM otherwise. */
int sethostname(const char *name, size_t len);
/* setdomainname(2). umbrella-rainyday-user-unit-tests-built-by-pxx */
int setdomainname(const char *name, size_t len);

/* acct(2): turn process accounting on for a file, or off with NULL. Root only;
   EPERM otherwise, and ENOSYS where the kernel was built without it.
   busybox init/bootchartd.c:230 and :274 -- both spellings, file and NULL. */
int acct(const char *filename);

/* pause(2): sleep until a signal arrives. ALWAYS returns -1, with errno EINTR
   -- there is no success return, so `if (pause() == -1)' is true every time
   and is not an error check. busybox procps/mpstat.c:726. */
int pause(void);

/* nice(2): add `inc' to the calling process's nice value and return the NEW
   value. -1 IS A LEGAL RETURN (nice value -1), so a caller must set errno to 0
   before the call and test errno afterwards -- which is exactly what busybox
   runit/chpst.c:468 does. See src/unistd.c for why this is not a raw syscall. */
int nice(int inc);
/* initgroups(3) is setgroups() over the groups `user' belongs to, plus `group'
   itself. It reads /etc/group, so the note on <grp.h> about NSS applies. */
int initgroups(const char *user, gid_t group);

/* syscall(2): the raw kernel interface, for calls the PAL has no entry for.
   The numbers live in <sys/syscall.h>, and they are per-target -- arm32 and
   xtensa have none, so naming one there is a compile error rather than a call
   to whatever that number means on the wrong architecture.

   ALWAYS FETCHES SIX ARGUMENTS, whatever was passed: the number decides how
   many the kernel reads, and a variadic wrapper cannot know it. That is what
   every libc does; the kernel never looks at the extra words. */
long syscall(long number, ...);

/* getlogin_r/getlogin answer from LOGNAME, then USER, then the passwd entry
   for the real uid -- NOT from utmp and the controlling terminal, which is
   what glibc does and which pxx's targets have no way to provide. See
   src/unistd.c. getlogin_r returns 0 or an errno value, never -1. */
int getlogin_r(char *buf, size_t bufsize);
char *getlogin(void);

/* Descriptor duplication. dup picks the lowest free fd; dup2 forces newfd,
   closing it first if it was open. */
int dup(int oldfd);

/* Working directory and links. chdir is process-global. */
int chdir(const char *path);

/* Process and user ids. geteuid was already present; these are its siblings. */
int getuid(void);
int getgid(void);
int getegid(void);
int getppid(void);

int pipe(int fds[2]);
/* GNU/Linux pipe2(2): O_CLOEXEC / O_NONBLOCK / O_DIRECT set atomically at
   creation (libcap's psx and cap_launch). feature-crtl-pipe2 */
int pipe2(int fds[2], int flags);
unsigned int sleep(unsigned int seconds);
int usleep(unsigned int usec);
int getpagesize(void);
int getdtablesize(void);

/* 1 when fd refers to a terminal (the TCGETS ioctl), 0 otherwise. */
int isatty(int fd);
int symlink(const char *target, const char *linkpath);
int link(const char *oldpath, const char *newpath);
int dup2(int oldfd, int newfd);
int getpid(void);
char *getcwd(char *buf, size_t size);
char *getwd(char *buf);   /* buf holds PATH_MAX bytes */
int unlink(const char *path);
int rmdir(const char *path);
int ftruncate(int fd, off_t length);
int truncate(const char *path, off_t length);
int access(const char *path, int mode);
int fchown(int fd, uid_t owner, gid_t group);
int chown(const char *path, uid_t owner, gid_t group);
int lchown(const char *path, uid_t owner, gid_t group);
uid_t geteuid(void);
ssize_t readlink(const char *path, char *buf, size_t bufsz);

/* The directory-relative spellings (AT_* flags in <fcntl.h>). See
   <sys/stat.h> for why a dirfd-only-AT_FDCWD version would be worse than none. */
int unlinkat(int dirfd, const char *path, int flags);
ssize_t readlinkat(int dirfd, const char *path, char *buf, size_t bufsz);
int fchownat(int dirfd, const char *path, uid_t owner, gid_t group, int flags);
int faccessat(int dirfd, const char *path, int mode, int flags);
/* access() with the EFFECTIVE uid/gid (glibc and the BSDs; gnulib's
   findprog, in GNU make, calls eaccess). */
int eaccess(const char *path, int mode);
int euidaccess(const char *path, int mode);
int linkat(int olddirfd, const char *oldpath, int newdirfd, const char *newpath, int flags);
int symlinkat(const char *target, int newdirfd, const char *linkpath);

/* getentropy(3): up to 256 random bytes, all or nothing. */
int getentropy(void *buf, size_t len);

/* pathconf/fpathconf: per-file limits; confstr: configuration strings. */
long pathconf(const char *path, int name);
long fpathconf(int fd, int name);
size_t confstr(int name, char *buf, size_t len);
int execve(const char *path, char *const argv[], char *const envp[]);
int execvp(const char *file, char *const argv[]);
int execvpe(const char *file, char *const argv[], char *const envp[]);

/* THE LIST FORMS. Each takes the arguments as a NULL-terminated variadic list
   rather than an array, and the NULL is load-bearing: without it the wrapper
   keeps fetching arguments past the end and hands the kernel whatever the
   stack held. Every one of these is a thin wrapper over execv/execve/execvp
   -- there is no separate syscall.

   execle's envp comes AFTER the terminating NULL, which is the one genuinely
   surprising part of the family's shape and the reason it is spelled out here.

   The `l' forms cap the argument list at 63 plus the terminator; a longer one
   fails with E2BIG rather than truncating, since a truncated argv runs the
   program with fewer arguments than the caller wrote and nothing says so. */
int execl(const char *path, const char *arg, ...);
int execlp(const char *file, const char *arg, ...);
int execle(const char *path, const char *arg, ...);
int execv(const char *path, char *const argv[]);
long sysconf(int name);

/* _exit(2) — _Exit's POSIX spelling: terminate without running atexit handlers
   or flushing streams. Deliberately NOT an alias of exit(). */
void _exit(int status);

/* fchdir/ttyname go through /proc/self/fd/N (no PAL syscall exists for either),
   so they are LINUX-ONLY and need /proc mounted; without it they fail cleanly
   rather than guessing. ttyname returns a pointer into a static buffer. */
int fchdir(int fd);
int ttyname_r(int fd, char *buf, size_t buflen);
char *ttyname(int fd);

/* Found building dropbear (feature-c-dropbear-builds-with-pxx). glibc
   declares all of these here. */
char *getusershell(void);
void setusershell(void);
void endusershell(void);
int daemon(int nochdir, int noclose);
char *getpass(const char *prompt);
int fexecve(int fd, char *const argv[], char *const envp[]);

/* Declared and defined, but every one of them FAILS with ENOSYS. They exist so
   that a program carrying a code path it never takes can still LINK — see the
   note in the sibling unistd.c. A caller that does take the path gets
   -1/ENOSYS, never a silent no-op.

   chroot and the set*id family have no PAL entry at all. fork/vfork ARE real
   now: the entry they needed existed the whole time under the name PalVfork
   while its body issued SYS_fork. So is setgroups, which PalSetGroups serves.
   See lib/crtl/src/unistd.c. */
int chroot(const char *path);
pid_t fork(void);
pid_t vfork(void);
int setuid(uid_t uid);
int setgid(gid_t gid);
int seteuid(uid_t uid);
int setegid(gid_t gid);
int setresuid(uid_t ruid, uid_t euid, uid_t suid);
int setresgid(gid_t rgid, gid_t egid, gid_t sgid);
int setreuid(uid_t ruid, uid_t euid);
int setregid(gid_t rgid, gid_t egid);
int getresuid(uid_t *ruid, uid_t *euid, uid_t *suid);
int getresgid(gid_t *rgid, gid_t *egid, gid_t *sgid);
int setgroups(size_t n, const gid_t *list);

/* getopt — POSIX 2018 declares it here, and that is where every program that
   uses it without <getopt.h> expects to find it (busybox's getopt32 among
   them). The impl is in the sibling unistd.c, so it arrives with this header
   through the ordinary crtl auto-pull.

   `optreset` is BSD's; glibc has no such variable and resets on optind == 0
   instead. Both spellings are supported, because busybox picks between them at
   compile time on __GLIBC__ and real code in the wild does the same.

   GNU argument PERMUTATION IS implemented (`cat file -n` finds the `-n`),
   using glibc's own deferred-exchange structure, so an option's separate
   argument is consumed from its ORIGINAL position rather than the permuted
   one. A leading ':' for silent missing-argument reporting is supported too.

   NOT implemented: the leading `+` / `-` optstring modes, and getopt_long. */
extern char *optarg;
extern int optind, opterr, optopt, optreset;
int getopt(int argc, char *const argv[], const char *optstring);

/* getopt_long(3) and `struct option` are declared in <getopt.h> only, as
   glibc declares them: a program that includes <unistd.h> and has its own
   `struct option` (git's parse-options.h) is valid C with glibc.
   bug-crtl-unistd-h-declares-getopts-struct-option */

/* GNU, as glibc's <unistd.h> under _GNU_SOURCE (glibc 2.30 / 2.34): the
   calling THREAD's kernel id, sync of one descriptor's filesystem, and
   closing a whole range of descriptors at once. Plain syscalls; ENOSYS on a
   target whose table lacks the number. systemd uses all three.
   feature-crtl-gettid-syncfs-close-range-renameat2 */
#ifdef _GNU_SOURCE
pid_t gettid(void);
int syncfs(int fd);
#ifndef CLOSE_RANGE_UNSHARE
#define CLOSE_RANGE_UNSHARE   (1U << 1)   /* linux/close_range.h */
#define CLOSE_RANGE_CLOEXEC   (1U << 2)
#endif
int close_range(unsigned int first, unsigned int last, int flags);
/* More of the same (systemd): dup2 with O_CLOEXEC, the in-kernel copy, and
   glibc's malloc'd working directory that prefers $PWD when it is still
   right. feature-crtl-dup3-copy-file-range-get-current-dir-name */
int dup3(int oldfd, int newfd, int flags);
ssize_t copy_file_range(int fd_in, off_t *off_in, int fd_out, off_t *off_out,
                        size_t len, unsigned int flags);
char *get_current_dir_name(void);
#endif

/* lockf(3): a lock on the rest of the file or LEN bytes from the position */
#ifndef F_ULOCK
#define F_ULOCK 0
#define F_LOCK  1
#define F_TLOCK 2
#define F_TEST  3
#endif
int lockf(int fd, int cmd, off_t len);

#endif
