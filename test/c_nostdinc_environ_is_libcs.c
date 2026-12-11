/* SPDX-License-Identifier: Zlib */
/* -nostdinc: a unit naming `environ` / program_invocation_short_name (as
   glibc's <unistd.h> and <errno.h> declare them under _GNU_SOURCE) uses the
   system libc's, which its startup fills. pxx stopped the compile: "the init
   thunk needs environ but __pxx_set_environ was not pulled" -- the crtl pull
   is off under -nostdinc and the environ predicate was not (gcc's libiberty
   and libbacktrace against glibc headers). Linked by gcc with
   c_nostdinc_environ_is_libcs_host.c. */
extern char **environ;
extern char *program_invocation_short_name;
const char *pxx_short_name (void) { return program_invocation_short_name; }
int pxx_env_count (void) { int n = 0; while (environ[n]) n++; return n; }
