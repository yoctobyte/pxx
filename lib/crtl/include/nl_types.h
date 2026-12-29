/* SPDX-License-Identifier: Zlib */
/* C runtime: <nl_types.h> (POSIX): message catalogues. There are none here, so
   catopen fails with ENOENT and catgets gives back the program's own text. */
#ifndef _CRTL_NL_TYPES_H
#define _CRTL_NL_TYPES_H
#define NL_SETD 1
#define NL_CAT_LOCALE 1
typedef void *nl_catd;
typedef int nl_item;
nl_catd catopen(const char *name, int flag);
char *catgets(nl_catd cat, int set, int number, const char *string);
int catclose(nl_catd cat);
#endif
