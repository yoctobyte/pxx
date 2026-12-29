/* SPDX-License-Identifier: Zlib */
/* C runtime: <error.h>. The output is glibc's, byte for byte. */
#include <error.h>
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>   /* program_invocation_name */

void (*error_print_progname)(void);
unsigned int error_message_count;
int error_one_per_line;

static void crtl_error_tail(int status, int errnum, const char *fmt, va_list ap)
{
  vfprintf(stderr, fmt, ap);
  error_message_count++;
  if (errnum) fprintf(stderr, ": %s", strerror(errnum));
  putc('\n', stderr);
  fflush(stderr);
  if (status) exit(status);
}

void error(int status, int errnum, const char *fmt, ...)
{
  va_list ap;
  fflush(stdout);
  if (error_print_progname) error_print_progname();
  else fprintf(stderr, "%s: ", program_invocation_name ? program_invocation_name : "");
  va_start(ap, fmt);
  crtl_error_tail(status, errnum, fmt, ap);
  va_end(ap);
}

void error_at_line(int status, int errnum, const char *file, unsigned int line, const char *fmt, ...)
{
  static const char *last_file;
  static unsigned int last_line;
  va_list ap;
  if (error_one_per_line) {
    if (last_line == line &&
        (file == last_file || (file && last_file && strcmp(file, last_file) == 0))) return;
    last_file = file; last_line = line;
  }
  fflush(stdout);
  if (error_print_progname) error_print_progname();
  else fprintf(stderr, "%s:", program_invocation_name ? program_invocation_name : "");
  if (file) fprintf(stderr, "%s:%u: ", file, line);
  else putc(' ', stderr);
  va_start(ap, fmt);
  crtl_error_tail(status, errnum, fmt, ap);
  va_end(ap);
}
