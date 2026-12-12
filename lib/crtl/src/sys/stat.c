/* SPDX-License-Identifier: Zlib */
/*
 * C runtime: sys/stat — libc-free stat/fstat/lstat/mkdir/fchmod for sqlite's
 * unix VFS. The three stat variants call the Pascal PAL, which issues statx(2)
 * (arch-neutral: one struct layout on every target) and returns the fields
 * sqlite needs in the fixed __pxx_statbuf record below. sqlite keys its POSIX
 * lock manager on (st_dev, st_ino), so those come back real, not zeroed.
 */

#define _GNU_SOURCE 1   /* statx, struct statx */
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <sys/syscall.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>

/* Mirrors TPxxStatBuf (lib/rtl/pxxcio.pas): 5 x int64 + 2 x int32 = 48 bytes,
   identical layout on every target. */
struct __pxx_statbuf {
  long long size;
  long long mtime;
  long long ino;
  long long dev;
  long long blocks;
  int       mode;
  int       blksize;
  /* Appended, so the existing field offsets are unchanged. These were
     hardcoded in fill() below — nlink to 1, uid/gid/rdev to 0, and atime and
     ctime to mtime — which is silently wrong for anything that compares them.
     statx returns all of them; they were simply never carried across. */
  long long nlink;
  long long rdev;
  long long atime;
  long long ctime;
  int       uid;
  int       gid;
  /* appended again: the nanosecond halves, for st_atim/st_mtim/st_ctim */
  long long atime_nsec;
  long long mtime_nsec;
  long long ctime_nsec;
};

extern int __pxx_fstat(int fd, struct __pxx_statbuf *sb);
extern int __pxx_stat(const char *path, struct __pxx_statbuf *sb);
extern int __pxx_lstat(const char *path, struct __pxx_statbuf *sb);
extern int __pxx_mkdir(const char *path, int mode);
extern int __pxx_fchmod(int fd, int mode);
extern int __pxx_chmod(const char *path, int mode);
extern int __pxx_mknod(const char *path, int mode, long long dev);
extern int __pxx_umask(int mask);

static void fill(struct stat *buf, const struct __pxx_statbuf *sb) {
  buf->st_dev     = (dev_t)sb->dev;
  buf->st_ino     = (ino_t)sb->ino;
  buf->st_mode    = (mode_t)sb->mode;
  buf->st_nlink   = (nlink_t)sb->nlink;
  buf->st_uid     = (uid_t)sb->uid;
  buf->st_gid     = (gid_t)sb->gid;
  buf->st_rdev    = (dev_t)sb->rdev;
  buf->st_size    = (off_t)sb->size;
  buf->st_blksize = (blksize_t)sb->blksize;
  buf->st_blocks  = (blkcnt_t)sb->blocks;
  buf->st_atim.tv_sec  = (long)sb->atime;
  buf->st_atim.tv_nsec = (long)sb->atime_nsec;
  buf->st_mtim.tv_sec  = (long)sb->mtime;
  buf->st_mtim.tv_nsec = (long)sb->mtime_nsec;
  buf->st_ctim.tv_sec  = (long)sb->ctime;
  buf->st_ctim.tv_nsec = (long)sb->ctime_nsec;
}

/* The PAL stat calls return the raw syscall result: 0 on success, -errno on
   failure. Propagate -errno into errno — callers (notably sqlite's path
   resolver, appendOnePathElement) branch on `errno==ENOENT` to tell "file does
   not exist yet" (fine, create it) from a real error; without this, a stale
   errno made a missing file look like an I/O error and sqlite3_open a
   non-:memory: db returned SQLITE_CANTOPEN. */
int fstat(int fd, struct stat *buf) {
  struct __pxx_statbuf sb;
  int r = __pxx_fstat(fd, &sb);
  if (r >= 0) { fill(buf, &sb); return 0; }
  errno = -r;
  return -1;
}

int stat(const char *path, struct stat *buf) {
  struct __pxx_statbuf sb;
  int r = __pxx_stat(path, &sb);
  if (r >= 0) { fill(buf, &sb); return 0; }
  errno = -r;
  return -1;
}

int lstat(const char *path, struct stat *buf) {
  struct __pxx_statbuf sb;
  int r = __pxx_lstat(path, &sb);
  if (r >= 0) { fill(buf, &sb); return 0; }
  errno = -r;
  return -1;
}

/* LFS (_LARGEFILE64_SOURCE): struct stat64 is struct stat with a 64-bit
   st_size. On LP64 the two are the same layout, so the *64 calls go through
   the base path (the PAL's, right on every OS) and copy. On ILP32 Linux the
   base path's off_t is 32 bits and would truncate a file past 2 GiB, so the
   *64 calls ask statx directly (fstatat64 below), whose size is 64-bit.
   sqlite's os_unix.c imports these; e2fsprogs and util-linux use the type.
   feature-crtl-runtime-gaps-from-e2fsprogs-util-linux-dosfstools */
static void crtl_stat_widen(struct stat64 *d, const struct stat *s)
{
  d->st_dev = s->st_dev;     d->st_ino = s->st_ino;     d->st_mode = s->st_mode;
  d->st_nlink = s->st_nlink; d->st_uid = s->st_uid;     d->st_gid = s->st_gid;
  d->st_rdev = s->st_rdev;   d->st_size = s->st_size;   d->st_blksize = s->st_blksize;
  d->st_blocks = s->st_blocks;
  d->st_atim = s->st_atim;   d->st_mtim = s->st_mtim;   d->st_ctim = s->st_ctim;
}

#if defined(SYS_statx) && defined(__SIZEOF_LONG__) && __SIZEOF_LONG__ == 4
#define CRTL_STAT64_STATX 1
#endif

int fstatat64(int dirfd, const char *path, struct stat64 *buf, int flags);

int fstat64(int fd, struct stat64 *buf)
{
#ifdef CRTL_STAT64_STATX
  return fstatat64(fd, "", buf, 0x1000 /* AT_EMPTY_PATH */);
#else
  struct stat s;
  if (fstat(fd, &s) != 0) return -1;
  crtl_stat_widen(buf, &s);
  return 0;
#endif
}

int stat64(const char *path, struct stat64 *buf)
{
#ifdef CRTL_STAT64_STATX
  return fstatat64(-100 /* AT_FDCWD */, path, buf, 0);
#else
  struct stat s;
  if (stat(path, &s) != 0) return -1;
  crtl_stat_widen(buf, &s);
  return 0;
#endif
}

int lstat64(const char *path, struct stat64 *buf)
{
#ifdef CRTL_STAT64_STATX
  return fstatat64(-100 /* AT_FDCWD */, path, buf, 0x100 /* AT_SYMLINK_NOFOLLOW */);
#else
  struct stat s;
  if (lstat(path, &s) != 0) return -1;
  crtl_stat_widen(buf, &s);
  return 0;
#endif
}

/* The PAL returns the raw kernel convention (0, or a NEGATIVE errno). These two
   forwarded it straight out, so mkdir() on a missing parent returned -2 with
   errno untouched instead of -1/ENOENT. Found by tools/gcc_diff_probe.sh. */
int mkdir(const char *path, mode_t mode) {
  int rc = __pxx_mkdir(path, (int)mode);
  if (rc < 0) { errno = -rc; return -1; }
  return 0;
}

int fchmod(int fd, mode_t mode) {
  int rc = __pxx_fchmod(fd, (int)mode);
  if (rc < 0) { errno = -rc; return -1; }
  return 0;
}

int chmod(const char *path, mode_t mode) {
  int rc = __pxx_chmod(path, (int)mode);
  if (rc < 0) { errno = -rc; return -1; }
  return 0;
}

/* mknod creates a FIFO, a device node or a regular file, picked by the file
   type bits of `mode`. `dev` is consulted only for S_IFCHR/S_IFBLK, which is
   why mkfifo below can pass 0 and why busybox's libbb/copy_file.c -- which
   recreates whatever node type it found while copying a tree -- reaches this
   for FIFOs and sockets far more often than for real devices. */
int mknod(const char *path, mode_t mode, dev_t dev) {
  int rc = __pxx_mknod(path, (int)mode, (long long)dev);
  if (rc < 0) { errno = -rc; return -1; }
  return 0;
}

/* mkfifo IS mknod with S_IFIFO and no device number -- POSIX defines it that
   way, so it is spelled that way rather than given its own syscall path. */
int mkfifo(const char *path, mode_t mode) {
  return mknod(path, (mode & ~S_IFMT) | S_IFIFO, 0);
}

/* umask cannot fail and returns the PREVIOUS mask, so there is no -1/errno
   path here — the raw PAL result IS the answer. */
mode_t umask(mode_t mask) {
  return (mode_t)__pxx_umask((int)mask);
}

/* ---- the *at family -------------------------------------------------------
 * Over the raw syscall bridge rather than the PAL, because the PAL's stat entry
 * takes no flags and AT_SYMLINK_NOFOLLOW is the point of half the callers.
 *
 * fstatat is statx(2), the same call the PAL makes, decoded at the same
 * offsets (lib/rtl/platform/posix/platform_backend.pas DoStatx): statx has one
 * layout on every target, so this needs no per-arch struct. st_dev/st_rdev are
 * built with makedev(), which is the PAL's EncodeDevUser bit for bit -- a tree
 * walker compares the st_dev of fstatat against the st_dev of stat to notice a
 * mount point, and two encodings would make every directory a mount point. */
static unsigned int sx_u32(const unsigned char *p, int o)
{
  return (unsigned int)p[o] | ((unsigned int)p[o + 1] << 8) |
         ((unsigned int)p[o + 2] << 16) | ((unsigned int)p[o + 3] << 24);
}
static long long sx_s64(const unsigned char *p, int o)
{
  return (long long)((unsigned long long)sx_u32(p, o) |
                     ((unsigned long long)sx_u32(p, o + 4) << 32));
}

int fstatat(int dirfd, const char *path, struct stat *buf, int flags)
{
  unsigned char sx[256];
  /* STATX_BASIC_STATS (0x7ff): the fields struct stat has, nothing more */
#ifdef SYS_statx
  if (syscall(SYS_statx, (long)dirfd, path, (long)flags, 0x7ffL, sx) < 0)
    return -1;
#else
  errno = ENOSYS;
  return -1;
#endif
  buf->st_mode    = (mode_t)(sx_u32(sx, 0x1C) & 0xFFFF);
  buf->st_blksize = (blksize_t)sx_u32(sx, 0x04);
  buf->st_nlink   = (nlink_t)sx_u32(sx, 0x10);
  buf->st_uid     = (uid_t)sx_u32(sx, 0x14);
  buf->st_gid     = (gid_t)sx_u32(sx, 0x18);
  buf->st_ino     = (ino_t)sx_s64(sx, 0x20);
  buf->st_size    = (off_t)sx_s64(sx, 0x28);
  buf->st_blocks  = (blkcnt_t)sx_s64(sx, 0x30);
  buf->st_atim.tv_sec  = (long)sx_s64(sx, 0x40);
  buf->st_atim.tv_nsec = (long)sx_u32(sx, 0x48);
  buf->st_ctim.tv_sec  = (long)sx_s64(sx, 0x60);
  buf->st_ctim.tv_nsec = (long)sx_u32(sx, 0x68);
  buf->st_mtim.tv_sec  = (long)sx_s64(sx, 0x70);
  buf->st_mtim.tv_nsec = (long)sx_u32(sx, 0x78);
  buf->st_rdev = makedev(sx_u32(sx, 0x80), sx_u32(sx, 0x84));
  buf->st_dev  = makedev(sx_u32(sx, 0x88), sx_u32(sx, 0x8C));
  return 0;
}

/* fchmodat(2) has no flags argument; AT_SYMLINK_NOFOLLOW needs fchmodat2
   (Linux 6.6). Without it the answer is glibc's: Linux cannot change a
   symlink's mode, so EOPNOTSUPP rather than silently chmod'ing the target. */
int fchmodat(int dirfd, const char *path, mode_t mode, int flags)
{
  if (flags & ~AT_SYMLINK_NOFOLLOW) { errno = EINVAL; return -1; }
  if (flags) {
#ifdef SYS_fchmodat2
    return (int)syscall(SYS_fchmodat2, (long)dirfd, path, (long)mode, (long)flags);
#else
    errno = EOPNOTSUPP;
    return -1;
#endif
  }
#ifdef SYS_fchmodat
  return (int)syscall(SYS_fchmodat, (long)dirfd, path, (long)mode);
#else
  errno = ENOSYS;
  return -1;
#endif
}

int mkdirat(int dirfd, const char *path, mode_t mode)
{
#ifdef SYS_mkdirat
  return (int)syscall(SYS_mkdirat, (long)dirfd, path, (long)mode);
#else
  errno = ENOSYS;
  return -1;
#endif
}

int mknodat(int dirfd, const char *path, mode_t mode, dev_t dev)
{
#ifdef SYS_mknodat
  return (int)syscall(SYS_mknodat, (long)dirfd, path, (long)mode, (long)dev);
#else
  errno = ENOSYS;
  return -1;
#endif
}

int mkfifoat(int dirfd, const char *path, mode_t mode)
{
  return mknodat(dirfd, path, mode | S_IFIFO, 0);
}

/* fstatat64: statx's fields straight into the 64-bit struct where statx is
   there (the same offsets fstatat reads above), else fstatat and widen. */
int fstatat64(int dirfd, const char *path, struct stat64 *buf, int flags)
{
#ifdef SYS_statx
  unsigned char sx[256];
  if (syscall(SYS_statx, (long)dirfd, path, (long)flags, 0x7ffL, sx) < 0)
    return -1;
  buf->st_mode    = (mode_t)(sx_u32(sx, 0x1C) & 0xFFFF);
  buf->st_blksize = (blksize_t)sx_u32(sx, 0x04);
  buf->st_nlink   = (nlink_t)sx_u32(sx, 0x10);
  buf->st_uid     = (uid_t)sx_u32(sx, 0x14);
  buf->st_gid     = (gid_t)sx_u32(sx, 0x18);
  buf->st_ino     = (ino64_t)sx_s64(sx, 0x20);
  buf->st_size    = (off64_t)sx_s64(sx, 0x28);
  buf->st_blocks  = (blkcnt64_t)sx_s64(sx, 0x30);
  buf->st_atim.tv_sec  = (long)sx_s64(sx, 0x40);
  buf->st_atim.tv_nsec = (long)sx_u32(sx, 0x48);
  buf->st_ctim.tv_sec  = (long)sx_s64(sx, 0x60);
  buf->st_ctim.tv_nsec = (long)sx_u32(sx, 0x68);
  buf->st_mtim.tv_sec  = (long)sx_s64(sx, 0x70);
  buf->st_mtim.tv_nsec = (long)sx_u32(sx, 0x78);
  buf->st_rdev = makedev(sx_u32(sx, 0x80), sx_u32(sx, 0x84));
  buf->st_dev  = makedev(sx_u32(sx, 0x88), sx_u32(sx, 0x8C));
  return 0;
#else
  struct stat s;
  if (fstatat(dirfd, path, &s, flags) != 0) return -1;
  crtl_stat_widen(buf, &s);
  return 0;
#endif
}

/* statx(2) itself, for callers that want the fields struct stat lacks
   (systemd: stx_mnt_id, btime, STATX_ATTR_MOUNT_ROOT).
   feature-crtl-statx-file-handle-open-how */
int statx(int dirfd, const char *path, int flags, unsigned int mask, struct statx *buf)
{
#ifdef SYS_statx
  return (int)syscall(SYS_statx, (long)dirfd, path, (long)flags, (long)mask, buf);
#else
  (void)dirfd; (void)path; (void)flags; (void)mask; (void)buf;
  errno = ENOSYS;
  return -1;
#endif
}

/* lchmod(3), as glibc has it: a mode on the link itself, which Linux keeps
   only through fchmodat2 (EOPNOTSUPP for a symlink otherwise) */
int lchmod(const char *path, mode_t mode)
{
  return fchmodat(-100 /* AT_FDCWD */, path, mode, 0x100 /* AT_SYMLINK_NOFOLLOW */);
}
