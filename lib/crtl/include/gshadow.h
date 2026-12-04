/* SPDX-License-Identifier: Zlib */
/* C runtime: <gshadow.h>, glibc's: the group shadow database (gshadow(5)),
   name:password:admins:members. systemd's user-record tooling reads and
   writes it. The non-_r readers return static storage the next call
   overwrites. feature-crtl-gshadow-h */
#ifndef PXX_CRTL_GSHADOW_H
#define PXX_CRTL_GSHADOW_H 1

#include <stddef.h>
#include <stdio.h>

#define GSHADOW "/etc/gshadow"

struct sgrp {
  char *sg_namp;     /* group name */
  char *sg_passwd;   /* hashed password */
  char **sg_adm;     /* administrators, NULL-terminated */
  char **sg_mem;     /* members, NULL-terminated */
};

void setsgent(void);
void endsgent(void);
struct sgrp *getsgent(void);
struct sgrp *getsgnam(const char *name);
struct sgrp *sgetsgent(const char *s);
struct sgrp *fgetsgent(FILE *stream);
int getsgent_r(struct sgrp *res, char *buf, size_t buflen, struct sgrp **result);
int getsgnam_r(const char *name, struct sgrp *res, char *buf, size_t buflen, struct sgrp **result);
int sgetsgent_r(const char *s, struct sgrp *res, char *buf, size_t buflen, struct sgrp **result);
int fgetsgent_r(FILE *stream, struct sgrp *res, char *buf, size_t buflen, struct sgrp **result);
int putsgent(const struct sgrp *g, FILE *stream);

#endif
