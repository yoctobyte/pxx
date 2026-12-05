/* SPDX-License-Identifier: Zlib */
/*
 * C runtime: fcntl — libc-free file open + advisory-lock veneer for sqlite's
 * unix VFS. open()/openat()/creat() bottom out on __pxx_open (the shared PAL
 * open path, same one fopen uses); fcntl() forwards to __pxx_fcntl, a thin
 * pass-through to the fcntl(2) syscall. The `struct flock` the caller builds
 * matches the kernel's native layout on each target because off_t == the native
 * `long` (4 on ILP32, 8 on LP64), so no field translation is needed.
 */

#define _GNU_SOURCE 1   /* name_to_handle_at, struct file_handle */
#include <fcntl.h>
#include <stdarg.h>
#include <errno.h>
#include <unistd.h>
#include <sys/syscall.h>

extern int __pxx_open(const char *path, int flags, int mode);
extern int __pxx_fcntl(int fd, int cmd, long long arg);

/* The PAL returns the RAW kernel convention: a negative errno, not -1/errno.
   Every function here used to return that straight to the caller, so
   open("/missing") returned -2 and open("/", O_WRONLY) returned -21, with errno
   left untouched. `if (fd < 0)` still caught it, but `if (fd == -1)` did not,
   and perror()/strerror(errno) after a failed open printed "Success". unistd.c
   already converts on read/write/close/lseek; this file never did.
   Found by tools/gcc_diff_probe.sh. */
static int sysret(int rc) {
  if (rc < 0) { errno = -rc; return -1; }
  return rc;
}

/* glibc's __OPEN_NEEDS_MODE: the mode argument is there for O_CREAT and for
   O_TMPFILE, whose unnamed file gets that mode too (Rainyday tmpfiletest:
   open("/tmp", O_TMPFILE|O_RDWR, 0640) made a mode-0 file).
   bug-crtl-open-drops-the-mode-for-o-tmpfile */
#define PXX_OPEN_NEEDS_MODE(f) (((f) & O_CREAT) != 0 || ((f) & __O_TMPFILE) == __O_TMPFILE)

int open(const char *path, int flags, ...) {
  int mode = 0;
  if (PXX_OPEN_NEEDS_MODE(flags)) {
    va_list ap;
    va_start(ap, flags);
    mode = va_arg(ap, int);
    va_end(ap);
  }
  return sysret(__pxx_open(path, flags, mode));
}

int openat(int dirfd, const char *path, int flags, ...) {
  int mode = 0;
  if (PXX_OPEN_NEEDS_MODE(flags)) {
    va_list ap;
    va_start(ap, flags);
    mode = va_arg(ap, int);
    va_end(ap);
  }
  /* AT_FDCWD goes through the PAL's open like open() does; a real directory
     descriptor goes to openat(2) directly. Before toybox this refused every
     dirfd but AT_FDCWD with EBADF -- sqlite never passes one, a tree walker
     passes nothing else. */
  if (dirfd == AT_FDCWD) return sysret(__pxx_open(path, flags, mode));
#ifdef SYS_openat
  return (int)syscall(SYS_openat, (long)dirfd, path, (long)flags, (long)mode);
#else
  errno = ENOSYS;
  return -1;
#endif
}

int creat(const char *path, mode_t mode) {
  return sysret(__pxx_open(path, O_CREAT | O_WRONLY | O_TRUNC, (int)mode));
}

int fcntl(int fd, int cmd, ...) {
  va_list ap;
  long arg;
  va_start(ap, cmd);
  arg = va_arg(ap, long);   /* int (F_SETFL) or struct flock* — both fit a native long */
  va_end(ap);
  return sysret(__pxx_fcntl(fd, cmd, (long long)arg));
}

/* LFS (_LARGEFILE64_SOURCE) aliases sqlite's os_unix.c imports. off_t is already
   64-bit on LP64 and the native long on ILP32, so the *64 names are the SAME
   syscall path as the base ones — forward, no field translation. */
int open64(const char *path, int flags, ...) {
  int mode = 0;
  if (PXX_OPEN_NEEDS_MODE(flags)) {
    va_list ap;
    va_start(ap, flags);
    mode = va_arg(ap, int);
    va_end(ap);
  }
#if defined(__SIZEOF_LONG__) && __SIZEOF_LONG__ == 4
  /* what makes it open64 on ILP32: without O_LARGEFILE the kernel refuses a
     write or seek past 2 GiB (EFBIG/EOVERFLOW). 64-bit kernels force it.
     feature-crtl-runtime-gaps-from-e2fsprogs-util-linux-dosfstools */
  flags |= O_LARGEFILE;
#endif
  return sysret(__pxx_open(path, flags, mode));
}

int fcntl64(int fd, int cmd, ...) {
  va_list ap;
  long arg;
  va_start(ap, cmd);
  arg = va_arg(ap, long);
  va_end(ap);
  return sysret(__pxx_fcntl(fd, cmd, (long long)arg));
}

/* fallocate(2) and posix_fallocate(3).

   THE SYSCALL IS THE SAME ONE AND THE ERROR CONVENTIONS ARE NOT. fallocate
   returns -1 with errno set; posix_fallocate returns the error NUMBER and
   leaves errno alone. busybox's util-linux/fallocate.c depends on the second
   one exactly -- `if ((errno = posix_fallocate(fd, ofs, len)) != 0)' -- so an
   implementation that returned -1/errno would store -1 into errno and print
   "Unknown error -1" on every failure, while looking correct at a glance.

   syscall() in <unistd.h> has already turned the kernel's negative errno into
   -1-plus-errno, so posix_fallocate reads errno BACK rather than negating a
   return value. Doing it the other way -- calling __pxx_syscall directly to
   keep the raw value -- would work too and would put a second spelling of the
   same call in the tree; see the note in src/sys/statfs.c about the two
   conventions that already exist here.

   FOUR ARGUMENTS ON A 64-BIT TARGET AND SIX ON A 32-BIT ONE. The kernel's
   offset and len are loff_t -- 64 bits on every architecture, including the
   ones where `long' is 32 -- and a 32-bit target passes each as a LO/HI
   register pair. Handing the syscall four arguments there leaves the two high
   words as whatever was in those registers, so the call does not fail: it
   allocates at a random multi-gigabyte offset. crtl's own off_t is `long' and
   is therefore 32 bits on those targets, so the high word is always the sign
   extension and never anything else -- but it has to be PASSED, and passing it
   is the whole of the difference. Little-endian on all four targets, so lo
   first. */
#if !defined(SYS_fallocate)

/* arm32 and xtensa: <sys/syscall.h> names no numbers for them on purpose.
   THE GUARD IS A PREPROCESSOR TEST AND NOT A USE OF SYS_fallocate, because
   pxx's C frontend turns an undeclared identifier into 0 with a warning -- so
   the unguarded version of this file compiled for arm32 and called syscall
   number 0. Measured here 2026-09-02: the arm32 rows of
   test/c_crtl_fallocate.c came back wrong rather than absent. Same trap as
   src/sys/statfs.c and src/sys/select.c; filed as
   bug-c-an-undeclared-identifier-used-as-a-value-is-a-warning-not-an-error. */
static long pxx_fallocate_raw(int fd, int mode, off_t offset, off_t len) {
  (void)fd; (void)mode; (void)offset; (void)len;
  errno = ENOSYS;
  return -1;
}

#elif __SIZEOF_LONG__ == 8

static long pxx_fallocate_raw(int fd, int mode, off_t offset, off_t len) {
  return syscall(SYS_fallocate, (long)fd, (long)mode, (long)offset, (long)len);
}

#else

static long pxx_fallocate_raw(int fd, int mode, off_t offset, off_t len) {
  long long off64 = (long long)offset;
  long long len64 = (long long)len;
  return syscall(SYS_fallocate, (long)fd, (long)mode,
                 (long)(off64 & 0xFFFFFFFFLL), (long)(off64 >> 32),
                 (long)(len64 & 0xFFFFFFFFLL), (long)(len64 >> 32));
}

#endif

int fallocate(int fd, int mode, off_t offset, off_t len) {
  return pxx_fallocate_raw(fd, mode, offset, len) < 0 ? -1 : 0;
}

int posix_fallocate(int fd, off_t offset, off_t len) {
  int saved = errno;
  int rc;
  errno = 0;
  if (pxx_fallocate_raw(fd, 0, offset, len) < 0) {
    rc = errno;
    errno = saved;
    return rc;
  }
  errno = saved;
  return 0;
}

/* posix_fadvise(3). Three syscall shapes for one call: the 64-bit ABIs take
   (fd, off, len, advice); i386 has fadvise64_64 with each 64-bit value split
   into two registers; arm32 moved advice second (arm_fadvise64_64) so the
   64-bit pairs land in aligned register pairs. off_t is the native long here,
   so the high halves are its sign extension. riscv32 gets ENOSYS until
   something there needs it. */
int posix_fadvise(int fd, off_t offset, off_t len, int advice)
{
  long r;
  int e = errno;
#if defined(__x86_64__) || defined(__aarch64__)
  r = syscall(SYS_fadvise64, (long)fd, (long)offset, (long)len, (long)advice);
#elif defined(__i386__)
  r = syscall(SYS_fadvise64_64, (long)fd, (long)offset, offset < 0 ? -1L : 0L,
              (long)len, len < 0 ? -1L : 0L, (long)advice);
#elif defined(__arm__)
  r = syscall(SYS_arm_fadvise64_64, (long)fd, (long)advice, (long)offset,
              offset < 0 ? -1L : 0L, (long)len, len < 0 ? -1L : 0L);
#else
  (void)fd; (void)offset; (void)len; (void)advice;
  return ENOSYS;
#endif
  if (r < 0) { r = errno; errno = e; return (int)r; }
  return 0;
}

/* open_by_handle_at(2) and name_to_handle_at(2): the raw calls.
   feature-crtl-statx-file-handle-open-how */
int name_to_handle_at(int dirfd, const char *path, struct file_handle *handle,
                      int *mount_id, int flags)
{
#ifdef SYS_name_to_handle_at
  return (int)syscall(SYS_name_to_handle_at, (long)dirfd, path, handle, mount_id, (long)flags);
#else
  (void)dirfd; (void)path; (void)handle; (void)mount_id; (void)flags;
  errno = ENOSYS;
  return -1;
#endif
}

int open_by_handle_at(int mount_fd, struct file_handle *handle, int flags)
{
#ifdef SYS_open_by_handle_at
  return (int)syscall(SYS_open_by_handle_at, (long)mount_fd, handle, (long)flags);
#else
  (void)mount_fd; (void)handle; (void)flags;
  errno = ENOSYS;
  return -1;
#endif
}

/* sync_file_range(2), glibc's GNU extension in <fcntl.h>: write out (and/or
   wait on) a byte range of a file. git uses it to batch fsyncs
   (HAVE_SYNC_FILE_RANGE, set for Linux by its config.mak.uname). Three
   syscall shapes, as for posix_fadvise: the 64-bit ABIs take (fd, off, n,
   flags); i386 passes each 64-bit value as a lo/hi register pair; arm32 has
   only sync_file_range2, with flags SECOND so the pairs land in aligned
   register pairs. off64_t is 64 bits on every target, so the high words are
   real here, not a sign extension. Elsewhere (riscv32, wasm, xtensa) ENOSYS
   until something there needs it. -1 with errno, as glibc. */
int sync_file_range(int fd, off64_t offset, off64_t nbytes, unsigned int flags)
{
#if defined(__x86_64__) || defined(__aarch64__) || (defined(__riscv) && __riscv_xlen == 64)
  return syscall(SYS_sync_file_range, (long)fd, (long)offset, (long)nbytes, (long)flags) < 0 ? -1 : 0;
#elif defined(__i386__)
  return syscall(SYS_sync_file_range, (long)fd,
                 (long)(offset & 0xFFFFFFFFLL), (long)(offset >> 32),
                 (long)(nbytes & 0xFFFFFFFFLL), (long)(nbytes >> 32),
                 (long)flags) < 0 ? -1 : 0;
#elif defined(__arm__) && defined(SYS_sync_file_range2)
  return syscall(SYS_sync_file_range2, (long)fd, (long)flags,
                 (long)(offset & 0xFFFFFFFFLL), (long)(offset >> 32),
                 (long)(nbytes & 0xFFFFFFFFLL), (long)(nbytes >> 32)) < 0 ? -1 : 0;
#else
  (void)fd; (void)offset; (void)nbytes; (void)flags;
  errno = ENOSYS;
  return -1;
#endif
}

ssize_t splice(int fd_in, off_t *off_in, int fd_out, off_t *off_out, size_t len, unsigned int flags)
{
#ifdef SYS_splice
  return (ssize_t)syscall(SYS_splice, (long)fd_in, off_in, (long)fd_out, off_out, (long)len, (long)flags);
#else
  (void)fd_in; (void)off_in; (void)fd_out; (void)off_out; (void)len; (void)flags; errno = ENOSYS; return -1;
#endif
}

ssize_t tee(int fd_in, int fd_out, size_t len, unsigned int flags)
{
#ifdef SYS_tee
  return (ssize_t)syscall(SYS_tee, (long)fd_in, (long)fd_out, (long)len, (long)flags);
#else
  (void)fd_in; (void)fd_out; (void)len; (void)flags; errno = ENOSYS; return -1;
#endif
}

ssize_t vmsplice(int fd, const struct iovec *iov, size_t nr_segs, unsigned int flags)
{
#ifdef SYS_vmsplice
  return (ssize_t)syscall(SYS_vmsplice, (long)fd, iov, (long)nr_segs, (long)flags);
#else
  (void)fd; (void)iov; (void)nr_segs; (void)flags; errno = ENOSYS; return -1;
#endif
}

/* readahead(2). The 64-bit offset goes in one register on 64-bit targets,
   as a lo/hi pair on i386, and as an aligned pair after a pad on arm32
   (EABI). umbrella-rainyday-user-unit-tests-built-by-pxx */
ssize_t readahead(int fd, off64_t offset, size_t count)
{
#if defined(SYS_readahead) && defined(__SIZEOF_LONG__) && __SIZEOF_LONG__ == 8
  return (ssize_t)syscall(SYS_readahead, (long)fd, (long)offset, (long)count);
#elif defined(SYS_readahead) && defined(__i386__)
  return (ssize_t)syscall(SYS_readahead, (long)fd, (long)(unsigned long)offset,
                          (long)(offset >> 32), (long)count);
#elif defined(SYS_readahead) && defined(__arm__)
  return (ssize_t)syscall(SYS_readahead, (long)fd, 0L, (long)(unsigned long)offset,
                          (long)(offset >> 32), (long)count);
#else
  (void)fd; (void)offset; (void)count;
  errno = ENOSYS;
  return -1;
#endif
}
