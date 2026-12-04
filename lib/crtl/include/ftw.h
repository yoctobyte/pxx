/* SPDX-License-Identifier: Zlib */
/*
 * C runtime: <ftw.h> -- ftw(3) and nftw(3), file tree walks, as glibc.
 *
 * nftw flags: FTW_PHYS (do not follow symlinks), FTW_MOUNT (stay on one
 * file system), FTW_DEPTH (a directory after its contents, as FTW_DP),
 * FTW_ACTIONRETVAL (the callback steers: FTW_CONTINUE, FTW_STOP,
 * FTW_SKIP_SUBTREE, FTW_SKIP_SIBLINGS). FTW_CHDIR is refused (EINVAL)
 * rather than silently ignored. nopenfd is not a limit here: the walk keeps
 * one directory stream per level, as deep as the tree.
 * umbrella-rainyday-user-unit-tests-built-by-pxx
 */
#ifndef _CRTL_FTW_H
#define _CRTL_FTW_H

#include <sys/stat.h>

/* typeflag passed to the callback */
#define FTW_F    0   /* a file */
#define FTW_D    1   /* a directory (before its contents) */
#define FTW_DNR  2   /* a directory that cannot be read */
#define FTW_NS   3   /* stat failed */
#define FTW_SL   4   /* a symbolic link (FTW_PHYS) */
#define FTW_DP   5   /* a directory, after its contents (FTW_DEPTH) */
#define FTW_SLN  6   /* a symbolic link to nothing */

/* nftw flags */
#define FTW_PHYS          1
#define FTW_MOUNT         2
#define FTW_CHDIR         4
#define FTW_DEPTH         8
#define FTW_ACTIONRETVAL  16

/* FTW_ACTIONRETVAL answers */
#define FTW_CONTINUE      0
#define FTW_STOP          1
#define FTW_SKIP_SUBTREE  2
#define FTW_SKIP_SIBLINGS 3

struct FTW {
  int base;    /* offset of the name in the path */
  int level;   /* depth below the starting point */
};

int ftw(const char *dir, int (*fn)(const char *path, const struct stat *st, int flag),
        int nopenfd);
int nftw(const char *dir,
         int (*fn)(const char *path, const struct stat *st, int flag, struct FTW *f),
         int nopenfd, int flags);

#endif
