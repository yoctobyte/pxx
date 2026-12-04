/* SPDX-License-Identifier: Zlib */
#ifndef PXX_CRTL_FCNTL_H
#define PXX_CRTL_FCNTL_H 1

/* Minimal fcntl surface for sqlite's unix VFS (file open flags + advisory
   locking). Declarations only; unused with a `:memory:` database.

   THE ORIGINAL NOTE HERE SAID THE FLAG VALUES ARE "identical across the pxx
   cross targets", AND THAT IS TRUE ONLY OF THE TEN IT WAS WRITTEN ABOUT.
   O_DIRECTORY, O_NOFOLLOW, O_DIRECT and O_LARGEFILE are the four open() flags
   Linux does NOT define uniformly: arm and arm64 override asm-generic and
   effectively swap O_DIRECTORY with O_DIRECT. lib/rtl/platform.pas already
   carries the same split for PAL_OPEN_DIRECTORY, with the measurement behind
   it -- on ARM the x86 value made a real directory return EINVAL *and* made a
   regular file open succeed where the flag should have rejected it, so it is
   wrong in both directions and neither shows up as a compile error.
   Source of the values: the kernel's own arch/{arm,arm64}/include/uapi/asm/
   fcntl.h against include/uapi/asm-generic/fcntl.h. */

#include <sys/types.h>

#define O_RDONLY   00000000
#define O_WRONLY   00000001
#define O_RDWR     00000002
#define O_ACCMODE  00000003
#define O_CREAT    00000100
#define O_EXCL     00000200
#define O_NOCTTY   00000400
#define O_TRUNC    00001000
#define O_APPEND   00002000
#define O_NONBLOCK 00004000
#define O_SYNC     04010000
#define O_DSYNC    00010000
#define O_CLOEXEC  02000000

/* Uniform on every target we build for. */
#define O_ASYNC    00020000
#define O_NOATIME  01000000
#define O_PATH     010000000
#define O_NDELAY   O_NONBLOCK   /* the historical spelling; same bit */
#define FNDELAY    O_NDELAY     /* BSD spellings, as glibc has them */
#define FNONBLOCK  O_NONBLOCK
#define FASYNC     O_ASYNC
#define O_FSYNC    O_SYNC
#define O_RSYNC    O_SYNC

/* NOT uniform -- see the note at the top. arm and arm64 override asm-generic. */
#if defined(__arm__) || defined(__aarch64__)
#define O_DIRECTORY 00040000
#define O_NOFOLLOW  00100000
#define O_DIRECT    00200000
#define O_LARGEFILE 00400000
#define __O_TMPFILE 020000000
#else
#define O_DIRECT    00040000
#define O_LARGEFILE 00100000
#define O_DIRECTORY 00200000
#define O_NOFOLLOW  00400000
#define __O_TMPFILE 020000000
#endif
#define O_TMPFILE  (__O_TMPFILE | O_DIRECTORY)

/* O_LARGEFILE IS THE ONE VALUE HERE THAT DISAGREES WITH GLIBC ON PURPOSE.
   glibc defines it as 0 on a 64-bit userspace, because its off_t is already
   64-bit and the flag would be redundant; the KERNEL value is the one above on
   every target. crtl takes the kernel's, because crtl's callers reach the
   kernel directly through <sys/syscall.h> rather than through glibc's
   open(). A test comparing this name against gcc's view will differ on
   x86-64, and that difference is correct in both directions -- so
   test/c_crtl_header_constants.c asserts the kernel value and says why. */

/* lseek's whence: POSIX.1-2008 has <fcntl.h> define them too */
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2

/* fcntl commands */
#define F_DUPFD   0
#define F_GETFD   1
#define F_SETFD   2
#define F_GETFL   3
#define F_SETFL   4
#define F_GETLK   5
#define F_SETLK   6
#define F_SETLKW  7
/* open file description locks (Linux 3.15), the same on every target */
#define F_OFD_GETLK  36
#define F_OFD_SETLK  37
#define F_OFD_SETLKW 38
#define F_SETOWN  8   /* SIGIO delivery: kdrive's input drivers set the owner, then O_ASYNC */
#define F_GETOWN  9
/* Linux-specific commands (F_LINUX_SPECIFIC_BASE 1024), passed through like
   the rest. File seals: Xorg seals its memfd_create segments (Xext/shm.c). */
#define F_LINUX_SPECIFIC_BASE 1024
#define F_SETLEASE      (F_LINUX_SPECIFIC_BASE + 0)
#define F_GETLEASE      (F_LINUX_SPECIFIC_BASE + 1)
#define F_NOTIFY        (F_LINUX_SPECIFIC_BASE + 2)
/* POSIX.1-2008: F_DUPFD with FD_CLOEXEC set on the copy, atomically.
   wlroots duplicates every dmabuf and syncobj fd with it. */
#define F_DUPFD_CLOEXEC (F_LINUX_SPECIFIC_BASE + 6)
#define F_SETPIPE_SZ    (F_LINUX_SPECIFIC_BASE + 7)
#define F_GETPIPE_SZ    (F_LINUX_SPECIFIC_BASE + 8)
#define F_ADD_SEALS (F_LINUX_SPECIFIC_BASE + 9)
#define F_GET_SEALS (F_LINUX_SPECIFIC_BASE + 10)
#define F_SEAL_SEAL         0x0001
#define F_SEAL_SHRINK       0x0002
#define F_SEAL_GROW         0x0004
#define F_SEAL_WRITE        0x0008
#define F_SEAL_FUTURE_WRITE 0x0010

#define FD_CLOEXEC 1

/* lock types */
#define F_RDLCK 0
#define F_WRLCK 1
#define F_UNLCK 2

struct flock {
  short  l_type;
  short  l_whence;
  off_t  l_start;
  off_t  l_len;
  int    l_pid;
};

extern int open(const char *path, int flags, ...);
extern int openat(int dirfd, const char *path, int flags, ...);
extern int creat(const char *path, mode_t mode);
/* LFS: src/fcntl.c has had the body (O_LARGEFILE on ILP32) since sqlite's
   os_unix.c, but nothing declared it, so a caller that does not declare it
   itself -- e2fsprogs' unix_io.c under HAVE_OPEN64 -- was "call to undeclared
   function". glibc declares it here, under _LARGEFILE64_SOURCE. */
extern int open64(const char *path, int flags, ...);
extern int fcntl(int fd, int cmd, ...);


/* *at() family constants. These are Linux-ABI-wide, not per-arch: AT_FDCWD is
   -100 and the flag bits are fixed across every architecture, which is why
   they can sit here rather than in a per-target table the way syscall NUMBERS
   have to. busybox's touch/stat/chmod pass them. */
#define AT_FDCWD              (-100)
#define AT_SYMLINK_NOFOLLOW   0x100
#define AT_REMOVEDIR          0x200
#define AT_EACCESS            0x200   /* faccessat: same bit as AT_REMOVEDIR, as in Linux */
/* access() modes, which glibc's <fcntl.h> also defines
   (the modes "verbatim from <unistd.h>"; SEEK_* are above). faccessat
   callers include only <fcntl.h>: systemd's os-util.c passes F_OK. Same
   values as unistd.h, so a repeat is a legal identical redefinition. */
#define R_OK 4
#define W_OK 2
#define X_OK 1
#define F_OK 0
#define AT_SYMLINK_FOLLOW     0x400
#define AT_EMPTY_PATH         0x1000

/* fallocate(2) modes. Only the two busybox names are here; the rest of the
   kernel's set is deliberately absent, because a constant that no call site
   passes is a promise this runtime has not been asked to keep. */
#define FALLOC_FL_KEEP_SIZE   0x01
#define FALLOC_FL_PUNCH_HOLE  0x02

/* flock(2) operations. THESE LIVE HERE AND NOT ONLY IN <sys/file.h> because
   glibc puts them here too (bits/fcntl-linux.h), so code that includes just
   <fcntl.h> and writes LOCK_EX compiles there and must compile here. They are
   NOT related to `struct flock' above: that is fcntl record locking, this is
   a whole-file advisory lock on the open file description, and on Linux the
   two do not see each other. <sys/file.h> includes this header rather than
   repeating the numbers -- one definition site. */
#define LOCK_SH    1   /* shared */
#define LOCK_EX    2   /* exclusive */
#define LOCK_NB    4   /* OR'd in with one of the above: fail rather than block */
#define LOCK_UN    8   /* release */
#define LOCK_MAND  32  /* a mandatory flock ... */
#define LOCK_READ  64  /* ... allowing concurrent reads */
#define LOCK_WRITE 128 /* ... allowing concurrent writes */
#define LOCK_RW    192 /* ... allowing both */

/* posix_fallocate(3) RETURNS THE ERROR NUMBER AND DOES NOT SET errno. That is
   not a quirk of this implementation; it is what POSIX specifies, and busybox
   writes `if ((errno = posix_fallocate(fd, ofs, len)) != 0)' precisely because
   of it. An implementation that returned -1 and set errno would make that line
   assign -1 to errno and report "Unknown error -1" for every failure -- and
   would look right in every diff.

   fallocate(2) is the Linux call underneath and keeps the ordinary -1/errno
   convention. Two functions, two conventions, one syscall; the divergence is
   the reason both are declared here rather than one being written in terms of
   the other at a call site. */
extern int posix_fallocate(int fd, off_t offset, off_t len);

/* posix_fadvise(2): a hint, so it RETURNS THE ERROR NUMBER like
   posix_fallocate above. The values are the generic ones every Linux ABI pxx
   targets uses. */
#define POSIX_FADV_NORMAL     0
#define POSIX_FADV_RANDOM     1
#define POSIX_FADV_SEQUENTIAL 2
#define POSIX_FADV_WILLNEED   3
#define POSIX_FADV_DONTNEED   4
#define POSIX_FADV_NOREUSE    5
extern int posix_fadvise(int fd, off_t offset, off_t len, int advice);
extern int fallocate(int fd, int mode, off_t offset, off_t len);

/* GNU, as glibc's <fcntl.h> under _GNU_SOURCE: struct iovec (glibc declares
   vmsplice here; systemd's json-util.h relies on it), struct open_how, and
   the file-handle calls of open_by_handle_at(2).
   feature-crtl-statx-file-handle-open-how */
#ifdef _GNU_SOURCE
#include <sys/uio.h>
#include <linux/openat2.h>
#ifndef AT_STATX_SYNC_TYPE
#define AT_STATX_SYNC_TYPE    0x6000
#define AT_STATX_SYNC_AS_STAT 0x0000
#define AT_STATX_FORCE_SYNC   0x2000
#define AT_STATX_DONT_SYNC    0x4000
#endif
#ifndef AT_NO_AUTOMOUNT
#define AT_NO_AUTOMOUNT       0x800    /* do not automount the terminal component */
#endif
#ifndef AT_RECURSIVE
#define AT_RECURSIVE          0x8000   /* open_tree/mount_setattr: the whole subtree */
#endif
#ifndef AT_HANDLE_FID
#define AT_HANDLE_FID         0x200
#endif
#define MAX_HANDLE_SZ 128
/* splice(2)/tee(2)/vmsplice(2) flags */
#define SPLICE_F_MOVE     1
#define SPLICE_F_NONBLOCK 2
#define SPLICE_F_MORE     4
#define SPLICE_F_GIFT     8
struct file_handle {
  unsigned int handle_bytes;
  int handle_type;
  unsigned char f_handle[];
};
extern int name_to_handle_at(int dirfd, const char *path, struct file_handle *handle,
                             int *mount_id, int flags);
extern int open_by_handle_at(int mount_fd, struct file_handle *handle, int flags);
#endif

/* sync_file_range(2): write out and/or wait on a byte range (glibc, GNU).
   The flags are the kernel's. off64_t: 64 bits on every target, as glibc's
   __off64_t. */
#define SYNC_FILE_RANGE_WAIT_BEFORE     1
#define SYNC_FILE_RANGE_WRITE           2
#define SYNC_FILE_RANGE_WAIT_AFTER      4
#define SYNC_FILE_RANGE_WRITE_AND_WAIT  (SYNC_FILE_RANGE_WRITE | SYNC_FILE_RANGE_WAIT_BEFORE | SYNC_FILE_RANGE_WAIT_AFTER)
extern int sync_file_range(int fd, off64_t offset, off64_t nbytes, unsigned int flags);

/* splice(2), tee(2), vmsplice(2): glibc declares them here under
   _GNU_SOURCE (systemd's copy.c). feature-crtl-systemd-tail-batch-2 */
ssize_t splice(int fd_in, off_t *off_in, int fd_out, off_t *off_out, size_t len, unsigned int flags);
ssize_t tee(int fd_in, int fd_out, size_t len, unsigned int flags);
ssize_t vmsplice(int fd, const struct iovec *iov, size_t nr_segs, unsigned int flags);

/* readahead(2): start reading [offset, offset+count) of fd into the page
   cache. umbrella-rainyday-user-unit-tests-built-by-pxx */
ssize_t readahead(int fd, off64_t offset, size_t count);

#endif
