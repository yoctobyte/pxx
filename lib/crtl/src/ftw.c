/* SPDX-License-Identifier: Zlib */
/* C runtime: ftw/nftw (see <ftw.h>), a recursive walk over opendir/readdir.
   The order of entries is readdir's, as glibc's. A callback's nonzero answer
   stops the walk and is returned (without FTW_ACTIONRETVAL).
   umbrella-rainyday-user-unit-tests-built-by-pxx */
#include <ftw.h>
#include <dirent.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

typedef int (*crtl_nftw_fn)(const char *, const struct stat *, int, struct FTW *);

struct crtl_walk {
  crtl_nftw_fn fn;
  int flags;
  dev_t dev;
  char *path;
  size_t cap;
};

/* -1 = error (errno set), 0 = go on, >0 = stop with this value; with
   FTW_ACTIONRETVAL, FTW_SKIP_SIBLINGS comes back as -2 to the parent. */
static int crtl_walk_one(struct crtl_walk *w, size_t len, int base, int level)
{
  struct stat st;
  struct FTW f;
  int flag, r, isdir, rv = FTW_ACTIONRETVAL;
  int st_ok;

  if (w->flags & FTW_PHYS)
    st_ok = lstat(w->path, &st) == 0;
  else {
    st_ok = stat(w->path, &st) == 0;
    if (!st_ok && lstat(w->path, &st) == 0 && S_ISLNK(st.st_mode)) {
      flag = FTW_SLN;
      goto call_leaf;
    }
  }
  if (!st_ok) {
    if (errno != EACCES && errno != ENOENT && errno != ELOOP) return -1;
    if (level == 0) return -1;
    flag = FTW_NS;
    goto call_leaf;
  }
  if ((w->flags & FTW_MOUNT) && level > 0 && st.st_dev != w->dev) return 0;
  isdir = S_ISDIR(st.st_mode);
  if (!isdir) {
    flag = S_ISLNK(st.st_mode) ? FTW_SL : FTW_F;
    goto call_leaf;
  }

  {
    DIR *d = opendir(w->path);
    struct dirent *e;
    f.base = base; f.level = level;
    if (!d) {
      r = w->fn(w->path, &st, FTW_DNR, &f);
      goto answer;
    }
    if (!(w->flags & FTW_DEPTH)) {
      r = w->fn(w->path, &st, FTW_D, &f);
      if (w->flags & rv) {
        if (r == FTW_STOP) { closedir(d); return FTW_STOP; }
        if (r == FTW_SKIP_SUBTREE) { closedir(d); return 0; }
        if (r == FTW_SKIP_SIBLINGS) { closedir(d); return -2; }
      } else if (r) { closedir(d); return r; }
    }
    while ((e = readdir(d)) != 0) {
      size_t n;
      if (e->d_name[0] == '.' && (!e->d_name[1] || (e->d_name[1] == '.' && !e->d_name[2])))
        continue;
      n = strlen(e->d_name);
      if (len + 2 + n > w->cap) {
        size_t nc = (len + 2 + n) * 2;
        char *np = (char *)realloc(w->path, nc);
        if (!np) { closedir(d); errno = ENOMEM; return -1; }
        w->path = np; w->cap = nc;
      }
      w->path[len] = '/';
      memcpy(w->path + len + 1, e->d_name, n + 1);
      r = crtl_walk_one(w, len + 1 + n, (int)(len + 1), level + 1);
      w->path[len] = 0;
      if (r == -2) break;              /* FTW_SKIP_SIBLINGS from a child */
      if (r) { closedir(d); return r; }
    }
    closedir(d);
    if (w->flags & FTW_DEPTH) {
      f.base = base; f.level = level;
      r = w->fn(w->path, &st, FTW_DP, &f);
      goto answer;
    }
    return 0;
  }

call_leaf:
  f.base = base; f.level = level;
  r = w->fn(w->path, &st, flag, &f);
answer:
  if (w->flags & rv) {
    if (r == FTW_STOP) return FTW_STOP;
    if (r == FTW_SKIP_SIBLINGS) return -2;
    return 0;
  }
  return r;
}

int nftw(const char *dir,
         int (*fn)(const char *path, const struct stat *st, int flag, struct FTW *f),
         int nopenfd, int flags)
{
  struct crtl_walk w;
  struct stat st;
  size_t len = strlen(dir);
  int base, r;
  (void)nopenfd;
  if (flags & FTW_CHDIR) { errno = EINVAL; return -1; }
  w.fn = fn; w.flags = flags; w.dev = 0;
  if (((flags & FTW_PHYS) ? lstat(dir, &st) : stat(dir, &st)) == 0) w.dev = st.st_dev;
  w.cap = len + 256;
  w.path = (char *)malloc(w.cap);
  if (!w.path) { errno = ENOMEM; return -1; }
  memcpy(w.path, dir, len + 1);
  while (len > 1 && w.path[len - 1] == '/') w.path[--len] = 0;
  for (base = (int)len; base > 0 && w.path[base - 1] != '/'; base--) {}
  r = crtl_walk_one(&w, len, base, 0);
  free(w.path);
  if (r == -2) r = 0;
  return r;
}

/* ftw: nftw following symlinks, the callback without struct FTW. The
   three-argument callback is called through a trampoline that keeps it. */
static __thread int (*crtl_ftw_fn)(const char *, const struct stat *, int);

static int crtl_ftw_tramp(const char *p, const struct stat *st, int flag, struct FTW *f)
{
  (void)f;
  if (flag == FTW_SLN) flag = FTW_NS;   /* ftw reports a dangling link as FTW_NS */
  return crtl_ftw_fn(p, st, flag);
}

int ftw(const char *dir, int (*fn)(const char *path, const struct stat *st, int flag),
        int nopenfd)
{
  int (*saved)(const char *, const struct stat *, int) = crtl_ftw_fn;
  int r;
  crtl_ftw_fn = fn;
  r = nftw(dir, crtl_ftw_tramp, nopenfd, 0);
  crtl_ftw_fn = saved;
  return r;
}
