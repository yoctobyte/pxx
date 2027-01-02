/* SPDX-License-Identifier: Zlib */
#ifndef PXX_CRTL_DIRENT_H
#define PXX_CRTL_DIRENT_H 1

/* Directory reading, over the PAL's getdents64. REAL, not a stub.

   `struct dirent` below is the kernel's linux_dirent64 with the flexible name
   turned into a fixed 256-byte array — which is also exactly glibc's layout,
   so a record copied out of the syscall buffer needs no translation beyond the
   name copy.

   NAME_MAX is 255 on Linux, so 256 always holds a name plus its NUL. A longer
   one cannot arrive from the kernel; the reader still bounds the copy rather
   than trusting that, because the alternative to a bound is a stack smash from
   whatever a hostile filesystem returns. */

#include <sys/types.h>
#include <stddef.h>

#define NAME_MAX_DIRENT 255

struct dirent {
  unsigned long long d_ino;
  long long          d_off;
  unsigned short     d_reclen;
  unsigned char      d_type;
  char               d_name[256];
};

/* d_type values (getdents64). DT_UNKNOWN is not an error — some filesystems
   genuinely do not report the type and the caller must stat to find out. */
#define DT_UNKNOWN  0
#define DT_FIFO     1
#define DT_CHR      2
#define DT_DIR      4
#define DT_BLK      6
#define DT_REG      8
#define DT_LNK     10
#define DT_SOCK    12
#define DT_WHT     14
/* st_mode <-> d_type, as glibc defines them under _DEFAULT_SOURCE */
#define IFTODT(mode)    (((mode) & 0170000) >> 12)
#define DTTOIF(dirtype) ((dirtype) << 12)

/* glibc's tag (musl's is __dirstream too): code that forward-declares DIR
   without <dirent.h> writes `typedef struct __dirstream DIR;` (systemd's
   basic-forward.h), and that must name this struct. See FILE in stdio.h. */
typedef struct __dirstream DIR;

DIR *opendir(const char *name);
DIR *fdopendir(int fd);
#if (defined(__i386__) || defined(__arm__)) && defined(__PXX_SYSTEM_LIBC__)
/* i386 and arm32 against the host's glibc (--system-libs): struct dirent above is
   glibc's struct dirent64 (d_name at 19), so the calls that hand one over are
   glibc's 64 forms. glibc's plain readdir returns the 32-bit struct (d_name
   at 11): every name read as empty, MicroPython's os.listdir gave ['', ''].
   bug-crtl-stat-and-readdir-take-crtl-s-layout-to-i386-glibc */
struct dirent *readdir(DIR *d) __asm__("readdir64");
#else
struct dirent *readdir(DIR *d);
#endif
/* readdir_r(3): deprecated in POSIX 2008 but still called (libarchive's
   archive_read_disk_posix.c); a copy of readdir's entry, 0 or the error */
#if (defined(__i386__) || defined(__arm__)) && defined(__PXX_SYSTEM_LIBC__)
int readdir_r(DIR *d, struct dirent *entry, struct dirent **result) __asm__("readdir64_r");
#else
int readdir_r(DIR *d, struct dirent *entry, struct dirent **result);
#endif
int closedir(DIR *d);
void rewinddir(DIR *d);

/* scandir(3) and its comparator. BOTH, for the same reason as mlock/munlock:
   busybox miscutils/tree.c:43 is `scandir(dir, &entries, NULL, alphasort)', so
   the two arrive together or not at all.

   OWNERSHIP, because it is the part that leaks: scandir mallocs the array AND
   each entry; the caller frees every entry and then the array. On failure
   scandir frees everything it had taken and stores nothing through `namelist',
   so a caller that checks the return value never sees a partial array. */
#if (defined(__i386__) || defined(__arm__)) && defined(__PXX_SYSTEM_LIBC__)
int scandir(const char *dirp, struct dirent ***namelist,
            int (*filter)(const struct dirent *),
            int (*compar)(const struct dirent **, const struct dirent **)) __asm__("scandir64");
int alphasort(const struct dirent **a, const struct dirent **b) __asm__("alphasort64");
int versionsort(const struct dirent **a, const struct dirent **b) __asm__("versionsort64");
#else
int scandir(const char *dirp, struct dirent ***namelist,
            int (*filter)(const struct dirent *),
            int (*compar)(const struct dirent **, const struct dirent **));
int alphasort(const struct dirent **a, const struct dirent **b);
/* GNU: alphasort by strverscmp, so "event10" sorts after "event9" (libinput's
   path seat and quirks loader). feature-crtl-versionsort */
int versionsort(const struct dirent **a, const struct dirent **b);
#endif
int dirfd(DIR *d);

/* LFS / GNU, as glibc: struct dirent64 is struct dirent here (both are the
   kernel's linux_dirent64; d_ino and d_off are 64-bit already), readdir64 is
   readdir, and getdents64(2) under _GNU_SOURCE (glibc's bits/dirent_ext.h).
   systemd asserts the two structs interchangeable and reads getdents64 output
   through either. feature-crtl-dirent64-and-getdents64 */
#if defined(_GNU_SOURCE) || defined(_LARGEFILE64_SOURCE)
struct dirent64 {
  unsigned long long d_ino;
  long long          d_off;
  unsigned short     d_reclen;
  unsigned char      d_type;
  char               d_name[256];
};
struct dirent64 *readdir64(DIR *d);
#endif
#ifdef _GNU_SOURCE
ssize_t getdents64(int fd, void *buf, size_t len);
#endif

#endif
