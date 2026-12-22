/* SPDX-License-Identifier: Zlib */
/*
 * C runtime: <sys/mount.h> -- mount(2), umount(2), umount2(2) and the MS_
 * flags.
 *
 * The MS_ values are transcribed from this box's linux/mount.h BY SCRIPT
 * rather than by hand; they are a bitmask, so a wrong bit is not rejected --
 * it mounts with a DIFFERENT option and the failure appears later, as a device
 * node that works where nodev was asked for.
 *
 * MS_MGC_VAL IS NOT A FLAG. It is a magic prefix the kernel required before
 * 2.4 and now ignores if the top 16 bits match; busybox still ORs it in.
 * Keeping it in the same namespace as the flags is the kernel's own doing.
 *
 * Found attempting busybox rung 2: util-linux/mount.c, umount.c, switch_root.c.
 */
#ifndef _CRTL_SYS_MOUNT_H
#define _CRTL_SYS_MOUNT_H

#include <sys/ioctl.h>

#define MS_RDONLY        1            /* Mount read-only */
#define MS_NOSUID        2            /* Ignore suid and sgid bits */
#define MS_NODEV         4            /* Disallow access to device special files */
#define MS_NOEXEC        8            /* Disallow program execution */
#define MS_SYNCHRONOUS   16           /* Writes are synced at once */
#define MS_REMOUNT       32           /* Alter flags of a mounted FS */
#define MS_MANDLOCK      64           /* Allow mandatory locks on an FS */
#define MS_DIRSYNC       128          /* Directory modifications are synchronous */
#define MS_NOSYMFOLLOW   256          /* Do not follow symlinks */
#define MS_NOATIME       1024         /* Do not update access times. */
#define MS_NODIRATIME    2048         /* Do not update directory access times */
#define MS_BIND          4096         
#define MS_MOVE          8192         
#define MS_REC           16384        
#define MS_VERBOSE       32768        /* War is peace. Verbosity is silence.
                                        MS_VERBOSE is deprecated. */
#define MS_SILENT        32768        
#define MS_POSIXACL      (1<<16)      /* VFS does not apply the umask */
#define MS_UNBINDABLE    (1<<17)      /* change to unbindable */
#define MS_PRIVATE       (1<<18)      /* change to private */
#define MS_SLAVE         (1<<19)      /* change to slave */
#define MS_SHARED        (1<<20)      /* change to shared */
#define MS_RELATIME      (1<<21)      /* Update atime relative to mtime/ctime. */
#define MS_KERNMOUNT     (1<<22)      /* this is a kern_mount call */
#define MS_I_VERSION     (1<<23)      /* Update inode I_version field */
#define MS_STRICTATIME   (1<<24)      /* Always perform atime updates */
#define MS_LAZYTIME      (1<<25)      /* Update the on-disk [acm]times lazily */
#define MS_SUBMOUNT      (1<<26)      
#define MS_NOREMOTELOCK  (1<<27)      
#define MS_NOSEC         (1<<28)      
#define MS_BORN          (1<<29)      
#define MS_ACTIVE        (1<<30)      
#define MS_NOUSER        (1<<31)      
#define MS_MGC_VAL       0xC0ED0000   
#define MS_MGC_MSK       0xffff0000   
/* umount2(2)'s flags -- a different namespace from MS_ despite the shared
   call. MNT_FORCE and MNT_DETACH are the two busybox uses. */
#define MNT_FORCE       1
#define MNT_DETACH      2
#define MNT_EXPIRE      4
#define UMOUNT_NOFOLLOW 8

/* Block-device ioctls, from linux/fs.h -- they live here in practice because
   <sys/mount.h> is what a program that resizes or measures a device includes.
   BLKGETSIZE64 writes a u64 (BYTES); BLKGETSIZE writes a long (512-BYTE
   SECTORS). Confusing the two is off by a factor of 512 with no error. */
#define BLKRRPART    _IO(0x12, 95)
#define BLKGETSIZE   _IO(0x12, 96)
#define BLKFLSBUF    _IO(0x12, 97)
#define BLKSSZGET    _IO(0x12, 104)
#define BLKGETSIZE64 _IOR(0x12, 114, size_t)
/* The read-only, read-ahead and sector-limit half of the same block, from the
   same source. They are here rather than only in <linux/fs.h> because that is
   where glibc puts them (/usr/include/x86_64-linux-gnu/sys/mount.h:145-172,
   which #undefs the linux/fs.h spelling and redefines it) and therefore where
   a program looks: busybox miscutils/hdparm.c includes <linux/hdreg.h> and
   <sys/mount.h> and nothing else, and reaches for BLKRASET at :1674.

   `lib/crtl/include/linux/fs.h' already defined BLKRASET -- so this was not a
   missing NUMBER, it was a number in a header the caller never includes, which
   is the harder version to notice: grepping the tree finds it and the compile
   still refuses. */
#define BLKROSET     _IO(0x12, 93)
#define BLKROGET     _IO(0x12, 94)
#define BLKRASET     _IO(0x12, 98)
#define BLKRAGET     _IO(0x12, 99)
#define BLKFRASET    _IO(0x12, 100)
#define BLKFRAGET    _IO(0x12, 101)
#define BLKSECTSET   _IO(0x12, 102)
#define BLKSECTGET   _IO(0x12, 103)
#define BLKBSZGET    _IOR(0x12, 112, size_t)
#define BLKBSZSET    _IOW(0x12, 113, size_t)

/* `data' is filesystem-specific and may be NULL; `source' may be NULL for a
   filesystem that needs none (proc, sysfs). 0 or -1/errno. */
int mount(const char *source, const char *target, const char *fstype,
          unsigned long mountflags, const void *data);
/* umount(target) is umount2(target, 0). */
int umount(const char *target);
int umount2(const char *target, int flags);
/* pivot_root(2) has no POSIX home and no glibc header declares it -- callers
   write their own `extern int pivot_root(const char *, const char *);', which
   is exactly what busybox's util-linux/pivot_root.c does. Declared here anyway
   so the crtl name map can route an undeclared call to a crtl body instead of
   a glibc import; a caller that declares it itself gets an identical
   signature and nothing collides. */
int pivot_root(const char *new_root, const char *put_old);

/* The new mount API (Linux 5.2+, mount_setattr 5.12+), as glibc 2.36
   declares it, with glibc's guards: <linux/mount.h> defines the same struct
   and enum, and a program that includes both (systemd does) gets them once.
   systemd 259 calls all of these; libsystemd.a needed five at link. */
#include <stdint.h>
#include <stddef.h>
#include <fcntl.h>
#define MOUNT_ATTR_RDONLY       0x00000001
#define MOUNT_ATTR_NOSUID       0x00000002
#define MOUNT_ATTR_NODEV        0x00000004
#define MOUNT_ATTR_NOEXEC       0x00000008
#define MOUNT_ATTR__ATIME       0x00000070
#define MOUNT_ATTR_RELATIME     0x00000000
#define MOUNT_ATTR_NOATIME      0x00000010
#define MOUNT_ATTR_STRICTATIME  0x00000020
#define MOUNT_ATTR_NODIRATIME   0x00000080
#define MOUNT_ATTR_IDMAP        0x00100000
#define MOUNT_ATTR_NOSYMFOLLOW  0x00200000
#ifndef MOUNT_ATTR_SIZE_VER0
struct mount_attr {
  uint64_t attr_set;
  uint64_t attr_clr;
  uint64_t propagation;
  uint64_t userns_fd;
};
#endif
#define MOUNT_ATTR_SIZE_VER0    32
#define MOVE_MOUNT_F_SYMLINKS   0x00000001
#define MOVE_MOUNT_F_AUTOMOUNTS 0x00000002
#define MOVE_MOUNT_F_EMPTY_PATH 0x00000004
#define MOVE_MOUNT_T_SYMLINKS   0x00000010
#define MOVE_MOUNT_T_AUTOMOUNTS 0x00000020
#define MOVE_MOUNT_T_EMPTY_PATH 0x00000040
#define MOVE_MOUNT_SET_GROUP    0x00000100
#define MOVE_MOUNT_BENEATH      0x00000200
#define FSPICK_CLOEXEC          0x00000001
#define FSPICK_SYMLINK_NOFOLLOW 0x00000002
#define FSPICK_NO_AUTOMOUNT     0x00000004
#define FSPICK_EMPTY_PATH       0x00000008
#ifndef FSOPEN_CLOEXEC
enum fsconfig_command {
  FSCONFIG_SET_FLAG = 0,
# define FSCONFIG_SET_FLAG FSCONFIG_SET_FLAG
  FSCONFIG_SET_STRING = 1,
# define FSCONFIG_SET_STRING FSCONFIG_SET_STRING
  FSCONFIG_SET_BINARY = 2,
# define FSCONFIG_SET_BINARY FSCONFIG_SET_BINARY
  FSCONFIG_SET_PATH = 3,
# define FSCONFIG_SET_PATH FSCONFIG_SET_PATH
  FSCONFIG_SET_PATH_EMPTY = 4,
# define FSCONFIG_SET_PATH_EMPTY FSCONFIG_SET_PATH_EMPTY
  FSCONFIG_SET_FD = 5,
# define FSCONFIG_SET_FD FSCONFIG_SET_FD
  FSCONFIG_CMD_CREATE = 6,
# define FSCONFIG_CMD_CREATE FSCONFIG_CMD_CREATE
  FSCONFIG_CMD_RECONFIGURE = 7,
# define FSCONFIG_CMD_RECONFIGURE FSCONFIG_CMD_RECONFIGURE
  FSCONFIG_CMD_CREATE_EXCL = 8
# define FSCONFIG_CMD_CREATE_EXCL FSCONFIG_CMD_CREATE_EXCL
};
#endif
#define FSOPEN_CLOEXEC          0x00000001
#define FSMOUNT_CLOEXEC         0x00000001
#ifndef OPEN_TREE_CLONE
# define OPEN_TREE_CLONE    1
#endif
#ifndef OPEN_TREE_CLOEXEC
# define OPEN_TREE_CLOEXEC  O_CLOEXEC
#endif
int fsopen(const char *fs_name, unsigned int flags);
int fsmount(int fd, unsigned int flags, unsigned int ms_flags);
int move_mount(int from_dfd, const char *from_pathname, int to_dfd,
               const char *to_pathname, unsigned int flags);
int fsconfig(int fd, unsigned int cmd, const char *key, const void *value, int aux);
int fspick(int dfd, const char *path, unsigned int flags);
int open_tree(int dfd, const char *filename, unsigned int flags);
int mount_setattr(int dfd, const char *path, unsigned int flags,
                  struct mount_attr *uattr, size_t usize);

#endif
