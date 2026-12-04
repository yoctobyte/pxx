/* SPDX-License-Identifier: Zlib */
/*
 * C runtime: /etc/group lookups.
 *
 * The header said this "belongs to whichever corpus target first calls them".
 * That target arrived: a 79-applet busybox userland wants getgrnam (libbb/
 * bb_pwd.c), getgrgid (coreutils/stat.c) and getgrouplist (coreutils/id.c).
 * Found by attempting the target, feature-c-crtl-gaps-for-a-79-applet-busybox-
 * userland.
 *
 * NO NSS, exactly as pwd.c: this reads /etc/group and nothing else. A system
 * whose groups live in a directory service gets "no such group" here where
 * glibc would find one. Deliberate -- a libc-free runtime cannot dlopen a
 * name-service module -- and the right answer for the targets pxx exists for.
 *
 * A line longer than the buffer is SKIPPED rather than truncated, for pwd.c's
 * reason: a truncated line yields a plausible wrong group rather than a
 * failure.
 *
 * THE MEMBER LIST IS THE PART THAT IS NOT LIKE pwd.c. gr_mem is a
 * NULL-terminated array of pointers, so it needs storage of its own; it points
 * into the same line buffer, and is invalidated by the next call exactly as
 * the string fields are. A group with more than GR_MEM_MAX members is reported
 * with the first GR_MEM_MAX -- the alternative is failing a lookup that only
 * wanted the gid.
 */
#include <grp.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>

#define GR_LINE_MAX 4096
#define GR_MEM_MAX   256

static FILE *gr_fp;
static char  gr_line[GR_LINE_MAX];
static char *gr_mem[GR_MEM_MAX + 1];
static struct group gr_ent;

/* getgrnam/getgrgid's OWN result, and getgrouplist's own scratch. All three
   used to walk the file through getgrent, i.e. through gr_ent and gr_fp, and
   that had two visible effects (bug-c-toybox-test-suite-failures):
     - getgrouplist overwrote the struct a getgrgid had just returned. toybox
       `id root' keeps getgrgid(0) and calls getgrouplist before printing, so it
       printed the LAST line of /etc/group (gid=117(direwolf) on plexus).
     - each lookup rewound and closed gr_fp, so a caller in the middle of its
       own getgrent loop lost its place.
   glibc keeps them apart; so does this. */
static char  gq_line[GR_LINE_MAX];
static char *gq_mem[GR_MEM_MAX + 1];
static struct group gq_ent;
static char  gl_line[GR_LINE_MAX];
static char *gl_mem[GR_MEM_MAX + 1];
static struct group gl_ent;

/* Split at the next ':', NUL-terminating it; *next is the field after it, or
   NULL at end of line. Empty fields are legal (gr_passwd usually is). */
static char *gr_field(char *s, char **next) {
  char *p = s;
  if (!s) { *next = 0; return 0; }
  while (*p && *p != ':' && *p != '\n') p++;
  if (*p == '\0') { *next = 0; return s; }
  *p = '\0';
  *next = p + 1;
  return s;
}

/* Parse one /etc/group line in place. 0 for a line that is not an entry (a
   comment, a blank, or too few fields): skipped, not end of file. */
static int gr_parse(char *line, struct group *out, char **mem, int memmax) {
  char *rest, *f[4], *p;
  int i, n;

  if (line[0] == '#' || line[0] == '\n' || line[0] == '\0') return 0;

  rest = line;
  for (i = 0; i < 4; i++) {
    if (!rest && i < 3) return 0;      /* the member list may be absent */
    f[i] = rest ? gr_field(rest, &rest) : (char *)"";
    if (!f[i]) return 0;
  }
  /* Trailing newline on the member list. */
  p = f[3] + strlen(f[3]);
  while (p > f[3] && (p[-1] == '\n' || p[-1] == '\r')) *--p = '\0';

  /* Members: comma-separated, and an EMPTY field means zero members rather
     than one empty one -- `wheel:x:10:' is a group with nobody in it. */
  n = 0;
  if (f[3][0]) {
    p = f[3];
    while (*p && n < memmax) {
      mem[n++] = p;
      while (*p && *p != ',') p++;
      if (*p == ',') *p++ = '\0';
    }
  }
  mem[n] = 0;

  out->gr_name   = f[0];
  out->gr_passwd = f[1];
  out->gr_gid    = (gid_t)strtoul(f[2], 0, 10);
  out->gr_mem    = mem;
  return 1;
}

void setgrent(void) {
  if (gr_fp) { fclose(gr_fp); gr_fp = 0; }
  gr_fp = fopen("/etc/group", "r");
}

void endgrent(void) {
  if (gr_fp) { fclose(gr_fp); gr_fp = 0; }
}

/* The next parseable entry of `fp', into the given buffers, or NULL at the
   end. A line that did not fit has no newline: drain and skip it, rather than
   parsing its tail as a fresh entry. (A final line with no newline at all is
   kept, as before: fgets stops at EOF, so the check is for a line that
   filled the buffer.) */
static struct group *gr_next(FILE *fp, char *line, int linemax,
                             struct group *ent, char **mem) {
  while (fgets(line, linemax, fp)) {
    if (!strchr(line, '\n') && (int)strlen(line) == linemax - 1) {
      int c;
      while ((c = fgetc(fp)) != '\n' && c != EOF) { }
      continue;
    }
    if (gr_parse(line, ent, mem, GR_MEM_MAX)) return ent;
  }
  return 0;
}

struct group *getgrent(void) {
  if (!gr_fp) {
    gr_fp = fopen("/etc/group", "r");
    if (!gr_fp) return 0;
  }
  return gr_next(gr_fp, gr_line, (int)sizeof gr_line, &gr_ent, gr_mem);
}

/* fgetgrent: the next entry of a group-format stream the caller opened. */
struct group *fgetgrent(FILE *stream) {
  if (!stream) { errno = EINVAL; return 0; }
  return gr_next(stream, gr_line, (int)sizeof gr_line, &gr_ent, gr_mem);
}

/* NOT a wrapper pair -- see pwd.c's block comment for the contract difference
   that decides it (plain SKIPS an over-long line, _r must return ERANGE), and
   note grp.c has a SECOND reason of its own: the plain form gets a dedicated
   256-slot gr_mem array, while the _r form carves its member array out of
   whatever is left of the caller's buffer. Routing the plain one through _r
   would silently shrink a long group's member list to however many pointers
   fit after the line -- `wheel:x:10:alice,bob' reported with bob missing, on a
   file that works today.

   THE MEMBER ARRAY IS WHAT MAKES THIS DIFFERENT FROM pwd.c. gr_mem is a
   NULL-terminated array of POINTERS, so the reentrant form cannot just point
   into the caller's buffer -- it has to BUILD the array there too, which POSIX
   requires and which is why `buf' must be bigger for groups than for users.
   It is carved from whatever follows the line, aligned up for a pointer; if
   what is left cannot hold at least the terminating NULL slot, that is ERANGE
   and not a group with no members. Getting that wrong would report `wheel:x:10:
   alice,bob' as empty, which is a plausible wrong ANSWER rather than a
   failure. */
static int gr_lookup_r(const char *name, gid_t gid, int by_name,
                       struct group *grp, char *buf, size_t buflen,
                       struct group **result) {
  FILE *fp;

  if (result) *result = 0;
  if (!grp || !buf || !result || buflen == 0) return EINVAL;
  if (by_name && !name) return EINVAL;

  fp = fopen("/etc/group", "r");
  if (!fp) return ENOENT;

  while (fgets(buf, (int)buflen, fp)) {
    char **mem;
    size_t len, off, pad, al;
    int memmax;

    /* Same two causes as pwd.c's: too small, or a final line with no newline. */
    if (!strchr(buf, '\n') && !feof(fp)) { fclose(fp); return ERANGE; }

    len = strlen(buf);
    al  = sizeof(char *);
    off = len + 1;                       /* past the line's NUL */
    pad = (al - (off % al)) % al;
    if (off + pad + al > buflen) { fclose(fp); return ERANGE; }

    mem    = (char **)(void *)(buf + off + pad);
    memmax = (int)((buflen - (off + pad)) / al) - 1;   /* -1 for the NULL slot */
    if (memmax < 0) { fclose(fp); return ERANGE; }

    if (!gr_parse(buf, grp, mem, memmax)) continue;
    if (by_name ? (strcmp(grp->gr_name, name) == 0) : (grp->gr_gid == gid)) {
      fclose(fp);
      *result = grp;
      return 0;
    }
  }

  fclose(fp);
  return 0;                              /* not found: 0 with *result == NULL */
}

int getgrnam_r(const char *name, struct group *grp, char *buf, size_t buflen,
               struct group **result) {
  return gr_lookup_r(name, (gid_t)0, 1, grp, buf, buflen, result);
}

int getgrgid_r(gid_t gid, struct group *grp, char *buf, size_t buflen,
               struct group **result) {
  return gr_lookup_r(0, gid, 0, grp, buf, buflen, result);
}

/* One lookup on its own stream into gq_*: by name when `name', else by gid. */
static struct group *gr_find(const char *name, gid_t gid) {
  struct group *g;
  FILE *fp = fopen("/etc/group", "r");
  if (!fp) return 0;
  while ((g = gr_next(fp, gq_line, (int)sizeof gq_line, &gq_ent, gq_mem)) != 0)
    if (name ? strcmp(g->gr_name, name) == 0 : g->gr_gid == gid) break;
  fclose(fp);
  return g;
}

struct group *getgrnam(const char *name) {
  if (!name) return 0;
  return gr_find(name, (gid_t)0);
}

struct group *getgrgid(gid_t gid) {
  return gr_find(0, gid);
}

/* getgrouplist(3): every group `user' belongs to, with `group' first whether
   or not /etc/group lists it -- that argument is the user's PRIMARY gid from
   /etc/passwd, which is not a member entry.
 *
 * The return convention is the awkward part and is glibc's: *ngroups is BOTH
 * the caller's capacity on the way in and the real count on the way out, and
 * the result is -1 when the real count exceeded the capacity. Callers size a
 * buffer from a first failing call, so writing the true count on failure is
 * load-bearing rather than informational.
 */
int getgrouplist(const char *user, gid_t group, gid_t *groups, int *ngroups) {
  struct group *g;
  FILE *fp;
  int have = 0, cap;
  int i;

  if (!ngroups) return -1;
  cap = *ngroups;

  if (cap > 0 && groups) groups[0] = group;
  have = 1;

  fp = fopen("/etc/group", "r");
  while (fp && (g = gr_next(fp, gl_line, (int)sizeof gl_line, &gl_ent, gl_mem)) != 0) {
    char **m;
    if (g->gr_gid == group) continue;        /* already carried as primary */
    if (!user || !g->gr_mem) continue;
    for (m = g->gr_mem; *m; m++) {
      if (strcmp(*m, user) != 0) continue;
      /* A group may legitimately name the user twice, and two entries may
         share a gid; neither should produce a duplicate. */
      for (i = 0; i < have && i < cap; i++)
        if (groups && groups[i] == g->gr_gid) break;
      if (i < have && i < cap) break;
      if (have < cap && groups) groups[have] = g->gr_gid;
      have++;
      break;
    }
  }
  if (fp) fclose(fp);

  if (have > cap) { *ngroups = have; return -1; }
  *ngroups = have;
  return have;
}

int putgrent(const struct group *g, FILE *stream)
{
  int i;
  if (!g || !stream || !g->gr_name) { errno = EINVAL; return -1; }
  if (fprintf(stream, "%s:%s:%lu:", g->gr_name, g->gr_passwd ? g->gr_passwd : "",
              (unsigned long)g->gr_gid) < 0) return -1;
  for (i = 0; g->gr_mem && g->gr_mem[i]; i++)
    if (fprintf(stream, i ? ",%s" : "%s", g->gr_mem[i]) < 0) return -1;
  if (fputc('\n', stream) == EOF) return -1;
  return 0;
}
