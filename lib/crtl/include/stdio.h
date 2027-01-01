/* SPDX-License-Identifier: Zlib */
#ifndef PXX_CRTL_STDIO_H
#define PXX_CRTL_STDIO_H 1
/* glibc's guard too: code that declares its FILE * functions only after
   <stdio.h> tests for it (gmp.h's mpz_out_str/mpz_inp_str list _STDIO_H for
   glibc; gcc 4.7.4's mpq/out_str.c then called an undeclared function) */
#ifndef _STDIO_H
#define _STDIO_H 1
#endif

#include <stddef.h>
/* off_t and ssize_t, for fseeko/ftello and getdelim/getline. glibc's <stdio.h>
   declares those without exposing all of <sys/types.h>; ours has no such
   split, and pulling the whole header in is the honest spelling. */
#include <sys/types.h>

#ifndef NULL
#define NULL 0
#endif

#define EOF (-1)

/* The tag is glibc's and musl's: code that forward-declares FILE without
   <stdio.h> writes `typedef struct _IO_FILE FILE;` (systemd's
   basic-forward.h), and that must name this struct, or crtl's own stdio.c
   sees an incomplete FILE. */
typedef struct _IO_FILE FILE;

extern FILE *stdin;
extern FILE *stdout;
extern FILE *stderr;

#define BUFSIZ 8192
#define _IOFBF 0
#define _IOLBF 1
#define _IONBF 2
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
#define FILENAME_MAX 4096
#define L_tmpnam 20

#include <stdarg.h>

int printf(const char *fmt, ...);
int fprintf(FILE *stream, const char *fmt, ...);
/* open_memstream: a write-only stream into a growing heap buffer; *bufp and
   *sizep follow every write, and the caller frees *bufp after fclose. */
FILE *open_memstream(char **bufp, size_t *sizep);
/* fmemopen: a stream over SIZE bytes of BUF (allocated, and freed by
   fclose, when BUF is NULL); writes stop at SIZE. */
FILE *fmemopen(void *buf, size_t size, const char *mode);
int sprintf(char *s, const char *fmt, ...);
int snprintf(char *s, size_t n, const char *fmt, ...);
int vprintf(const char *fmt, va_list ap);
int vfprintf(FILE *stream, const char *fmt, va_list ap);
int vsprintf(char *s, const char *fmt, va_list ap);

/* asprintf/vasprintf — GNU, not C99. Allocate an exact-fit buffer with malloc
   and hand ownership to the caller; on failure *strp is NULL and the return is
   -1, which is glibc's behaviour and what callers in the wild rely on. */
int asprintf(char **strp, const char *fmt, ...);
int vasprintf(char **strp, const char *fmt, va_list ap);
int vsnprintf(char *s, size_t n, const char *fmt, va_list ap);

/* POSIX: formatted output straight to a DESCRIPTOR, bypassing FILE buffering.
   busybox's ash uses it for its trace output, where going through a FILE would
   interleave with the shell's own buffered writes. */
int dprintf(int fd, const char *fmt, ...);
int vdprintf(int fd, const char *fmt, va_list ap);
int sscanf(const char *s, const char *fmt, ...);
int vsscanf(const char *s, const char *fmt, va_list ap);
/* The stream forms. These read CHARACTER BY CHARACTER and unread the one that
   ended each field, so the stream is left exactly where the last conversion
   stopped -- a caller may keep reading from it. */
int fscanf(FILE *stream, const char *fmt, ...);
int vfscanf(FILE *stream, const char *fmt, va_list ap);
int scanf(const char *fmt, ...);
int vscanf(const char *fmt, va_list ap);
int puts(const char *s);
int fputs(const char *s, FILE *stream);
void perror(const char *msg);
int putchar(int c);
int fputc(int c, FILE *stream);
int putc(int c, FILE *stream);
int fgetc(FILE *stream);
int getc(FILE *stream);
int getchar(void);
int ungetc(int c, FILE *stream);
char *fgets(char *s, int n, FILE *stream);
FILE *fopen(const char *path, const char *mode);
FILE *fdopen(int fd, const char *mode);
/* popen runs `/bin/sh -c command'; pclose returns the raw wait status, as
   glibc does (use WEXITSTATUS). See src/stdio.c for why this runtime runs a
   shell now when system() historically did not. */
FILE *popen(const char *command, const char *mode);
int pclose(FILE *stream);
int fileno(FILE *stream);
FILE *freopen(const char *path, const char *mode, FILE *stream);
FILE *tmpfile(void);
char *tmpnam(char *s);
int fclose(FILE *stream);
int fflush(FILE *stream);
size_t fread(void *ptr, size_t size, size_t nmemb, FILE *stream);
size_t fwrite(const void *ptr, size_t size, size_t nmemb, FILE *stream);
int fseek(FILE *stream, long off, int whence);
long ftell(FILE *stream);
/* The off_t forms: the only spelling that is correct past 2GB on a 32-bit
   target, where `long' is 32 bits and off_t is not. */
int fseeko(FILE *stream, off_t off, int whence);
off_t ftello(FILE *stream);
/* fgetpos/fsetpos: ftello/fseeko's answer in an opaque type (no multibyte
   shift state to keep: crtl's streams are bytes). dhcpcd's print_option. */
typedef struct { off_t __pos; } fpos_t;
int fgetpos(FILE *stream, fpos_t *pos);
int fsetpos(FILE *stream, const fpos_t *pos);

/* POSIX.1-2008. The delimiter is KEPT and the result NUL-terminated; the
   return is the byte count before that NUL, so an embedded NUL survives, and
   -1 at end of file. *lineptr may start NULL with *n zero; the caller frees. */
ssize_t getdelim(char **lineptr, size_t *n, int delim, FILE *stream);
ssize_t getline(char **lineptr, size_t *n, FILE *stream);
void rewind(FILE *stream);
int feof(FILE *stream);
int ferror(FILE *stream);
void clearerr(FILE *stream);
int setvbuf(FILE *stream, char *buf, int mode, size_t size);
void setlinebuf(FILE *stream);
void setbuffer(FILE *stream, char *buf, size_t size);
int getw(FILE *stream);
int putw(int w, FILE *stream);
int fcloseall(void);
char *ctermid(char *s);
void setbuf(FILE *stream, char *buf);
int remove(const char *path);
int rename(const char *oldp, const char *newp);
int renameat(int olddirfd, const char *oldpath, int newdirfd, const char *newpath);
#ifdef _GNU_SOURCE
/* GNU renameat2 (glibc 2.28, <stdio.h>): renameat with RENAME_* flags. */
#define RENAME_NOREPLACE (1 << 0)
#define RENAME_EXCHANGE  (1 << 1)
#define RENAME_WHITEOUT  (1 << 2)
int renameat2(int olddirfd, const char *oldpath, int newdirfd, const char *newpath,
              unsigned int flags);
#endif

/* The _unlocked family — aliases of the plain spellings, since crtl's FILE has
   no lock to skip. Declared because real code (busybox's libbb) calls them by
   name for speed; see the note in the sibling stdio.c. */
int    fileno_unlocked(FILE *stream);
int    ferror_unlocked(FILE *stream);
int    feof_unlocked(FILE *stream);
void   clearerr_unlocked(FILE *stream);
int    fflush_unlocked(FILE *stream);
int    fputs_unlocked(const char *s, FILE *stream);
int    fputc_unlocked(int c, FILE *stream);
int    putc_unlocked(int c, FILE *stream);
int    putchar_unlocked(int c);
int    fgetc_unlocked(FILE *stream);
int    getc_unlocked(FILE *stream);
int    getchar_unlocked(void);
char  *fgets_unlocked(char *s, int n, FILE *stream);
size_t fread_unlocked(void *ptr, size_t size, size_t nmemb, FILE *stream);
size_t fwrite_unlocked(const void *ptr, size_t size, size_t nmemb, FILE *stream);
void   flockfile(FILE *stream);
void   funlockfile(FILE *stream);
int    ftrylockfile(FILE *stream);

#endif
