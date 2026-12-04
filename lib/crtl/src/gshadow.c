/* SPDX-License-Identifier: Zlib */
/* C runtime: the gshadow(5) database (see <gshadow.h>). One parser,
   sgetsgent_r, lays the line, then the two pointer lists, into the caller's
   buffer; every other reader feeds it a line. ERANGE when the buffer is too
   small, as glibc. */
#include <gshadow.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdint.h>
#include <errno.h>

static FILE *__pxx_sg_f;

/* split a comma list in place into ptrs; returns the count, or -1 if more
   than cap are needed */
static int __pxx_sg_list(char *s, char **ptrs, int cap)
{
  int n = 0;
  if (*s == '\0') { if (cap < 1) return -1; ptrs[0] = NULL; return 0; }
  for (;;) {
    char *c = strchr(s, ',');
    if (n + 1 >= cap) return -1;
    ptrs[n++] = s;
    if (!c) break;
    *c = '\0';
    s = c + 1;
  }
  ptrs[n] = NULL;
  return n;
}

static int __pxx_sg_count(const char *s)
{
  int n = 1;
  if (*s == '\0') return 0;
  for (; *s; s++) if (*s == ',') n++;
  return n;
}

int sgetsgent_r(const char *s, struct sgrp *res, char *buf, size_t buflen, struct sgrp **result)
{
  size_t len, off;
  char *f[4], *p, *nl, **ptrs;
  int i, na, nm;
  *result = NULL;
  if (!s || !res || !buf) return EINVAL;
  len = strcspn(s, "\n");
  if (len + 1 > buflen) return ERANGE;
  memcpy(buf, s, len);
  buf[len] = '\0';
  p = buf;
  for (i = 0; i < 3; i++) {
    nl = strchr(p, ':');
    if (!nl) return ENOENT;
    *nl = '\0';
    f[i] = p;
    p = nl + 1;
  }
  f[3] = p;
  if (strchr(f[3], ':')) return ENOENT;
  na = __pxx_sg_count(f[2]);
  nm = __pxx_sg_count(f[3]);
  off = (len + 1 + sizeof(char *) - 1) & ~(sizeof(char *) - 1);
  if (off + (size_t)(na + 1 + nm + 1) * sizeof(char *) > buflen) return ERANGE;
  ptrs = (char **)(buf + off);
  if (__pxx_sg_list(f[2], ptrs, na + 1) < 0) return ERANGE;
  if (__pxx_sg_list(f[3], ptrs + na + 1, nm + 1) < 0) return ERANGE;
  res->sg_namp = f[0];
  res->sg_passwd = f[1];
  res->sg_adm = ptrs;
  res->sg_mem = ptrs + na + 1;
  *result = res;
  return 0;
}

int fgetsgent_r(FILE *stream, struct sgrp *res, char *buf, size_t buflen, struct sgrp **result)
{
  char line[4096];
  int r;
  *result = NULL;
  while (fgets(line, sizeof line, stream)) {
    if (line[0] == '\n' || line[0] == '#') continue;
    r = sgetsgent_r(line, res, buf, buflen, result);
    if (r == ENOENT) continue;   /* a malformed line is skipped, as glibc */
    return r;
  }
  return ENOENT;
}

void setsgent(void)
{
  if (__pxx_sg_f) rewind(__pxx_sg_f);
  else __pxx_sg_f = fopen(GSHADOW, "re");
}

void endsgent(void)
{
  if (__pxx_sg_f) { fclose(__pxx_sg_f); __pxx_sg_f = NULL; }
}

int getsgent_r(struct sgrp *res, char *buf, size_t buflen, struct sgrp **result)
{
  *result = NULL;
  if (!__pxx_sg_f) setsgent();
  if (!__pxx_sg_f) return errno ? errno : ENOENT;
  return fgetsgent_r(__pxx_sg_f, res, buf, buflen, result);
}

int getsgnam_r(const char *name, struct sgrp *res, char *buf, size_t buflen, struct sgrp **result)
{
  FILE *f;
  int r;
  *result = NULL;
  f = fopen(GSHADOW, "re");
  if (!f) return errno == ENOENT ? 0 : errno;
  for (;;) {
    r = fgetsgent_r(f, res, buf, buflen, result);
    if (r) { *result = NULL; break; }
    if (strcmp(res->sg_namp, name) == 0) break;
  }
  fclose(f);
  return r == ENOENT ? 0 : r;
}

static struct sgrp __pxx_sg;
static char __pxx_sg_buf[8192];

#define __PXX_SG_RET(call) do { struct sgrp *__r; int __e = (call); \
    if (__e) { errno = __e == ENOENT ? errno : __e; return NULL; } return __r; } while (0)

struct sgrp *getsgent(void) { __PXX_SG_RET(getsgent_r(&__pxx_sg, __pxx_sg_buf, sizeof __pxx_sg_buf, &__r)); }
struct sgrp *sgetsgent(const char *s) { __PXX_SG_RET(sgetsgent_r(s, &__pxx_sg, __pxx_sg_buf, sizeof __pxx_sg_buf, &__r)); }
struct sgrp *fgetsgent(FILE *stream) { __PXX_SG_RET(fgetsgent_r(stream, &__pxx_sg, __pxx_sg_buf, sizeof __pxx_sg_buf, &__r)); }
struct sgrp *getsgnam(const char *name)
{
  struct sgrp *r;
  int e = getsgnam_r(name, &__pxx_sg, __pxx_sg_buf, sizeof __pxx_sg_buf, &r);
  if (e) { errno = e; return NULL; }
  return r;
}

static int __pxx_sg_putlist(char **l, FILE *f)
{
  int i;
  for (i = 0; l && l[i]; i++)
    if (fprintf(f, i ? ",%s" : "%s", l[i]) < 0) return -1;
  return 0;
}

int putsgent(const struct sgrp *g, FILE *stream)
{
  if (!g || !stream || !g->sg_namp) { errno = EINVAL; return -1; }
  if (fprintf(stream, "%s:%s:", g->sg_namp, g->sg_passwd ? g->sg_passwd : "") < 0) return -1;
  if (__pxx_sg_putlist(g->sg_adm, stream) || fputc(':', stream) == EOF) return -1;
  if (__pxx_sg_putlist(g->sg_mem, stream) || fputc('\n', stream) == EOF) return -1;
  return 0;
}
