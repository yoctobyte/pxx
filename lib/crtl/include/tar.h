/* SPDX-License-Identifier: Zlib */
/* C runtime: <tar.h> (POSIX): the ustar header. */
#ifndef _CRTL_TAR_H
#define _CRTL_TAR_H
#define TMAGIC "ustar"
#define TMAGLEN 6
#define TVERSION "00"
#define TVERSLEN 2
#define REGTYPE '0'
#define AREGTYPE '\0'
#define LNKTYPE '1'
#define SYMTYPE '2'
#define CHRTYPE '3'
#define BLKTYPE '4'
#define DIRTYPE '5'
#define FIFOTYPE '6'
#define CONTTYPE '7'
#define XHDTYPE 'x'
#define XGLTYPE 'g'
#define TSUID 04000
#define TSGID 02000
#define TSVTX 01000
#define TUREAD 0400
#define TUWRITE 0200
#define TUEXEC 0100
#define TGREAD 0040
#define TGWRITE 0020
#define TGEXEC 0010
#define TOREAD 0004
#define TOWRITE 0002
#define TOEXEC 0001
#endif
