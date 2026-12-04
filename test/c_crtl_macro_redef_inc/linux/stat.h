/* A uapi linux/stat.h on the program's -I path, as systemd ships one. It
   repeats the S_* macros crtl's <sys/stat.h> already defined, S_IFMT with a
   different spelling of the same value. */
#ifndef _LINUX_STAT_H
#define _LINUX_STAT_H
#define S_IFMT  00170000
#define S_IFDIR  0040000
#define S_ISDIR(m)	(((m) & S_IFMT) == S_IFDIR)
#endif
