/* SPDX-License-Identifier: Zlib */
/* C runtime: <error.h> -- the GNU error reporters.
 *
 *   error(st, en, fmt, ...)   "name: msg[: strerror(en)]\n" on stderr, then
 *                             exit(st) unless st is 0
 *   error_at_line(...)        "name:file:line: msg..."
 */
#ifndef _CRTL_ERROR_H
#define _CRTL_ERROR_H
void error(int status, int errnum, const char *fmt, ...);
void error_at_line(int status, int errnum, const char *file, unsigned int line, const char *fmt, ...);
extern void (*error_print_progname)(void);
extern unsigned int error_message_count;
extern int error_one_per_line;
#endif
