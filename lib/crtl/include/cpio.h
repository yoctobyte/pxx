/* SPDX-License-Identifier: Zlib */
/* C runtime: <cpio.h> (POSIX): the mode field of a cpio header. */
#ifndef _CRTL_CPIO_H
#define _CRTL_CPIO_H
#define MAGIC "070707"
#define C_IRUSR 0400
#define C_IWUSR 0200
#define C_IXUSR 0100
#define C_IRGRP 0040
#define C_IWGRP 0020
#define C_IXGRP 0010
#define C_IROTH 0004
#define C_IWOTH 0002
#define C_IXOTH 0001
#define C_ISUID 04000
#define C_ISGID 02000
#define C_ISVTX 01000
#define C_ISBLK 060000
#define C_ISCHR 020000
#define C_ISDIR 040000
#define C_ISFIFO 010000
#define C_ISSOCK 0140000
#define C_ISLNK 0120000
#define C_ISCTG 0110000
#define C_ISREG 0100000
#endif
