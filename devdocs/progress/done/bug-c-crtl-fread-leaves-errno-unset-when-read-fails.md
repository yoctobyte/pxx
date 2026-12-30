# bug: crtl's fread and fgetc leave errno unset when read() fails

Found by Nodisx (pixx-cc): busybox wget with FEATURE_WGET_TIMEOUT on puts its
socket in O_NONBLOCK and, after fread, tests `errno != EAGAIN && ferror()`.
When the body came after the headers, read() failed with EAGAIN, crtl set the
stream's error flag but left errno at 0, and wget died with "read error"
(2 of 5 Nodisx image tests).

lib/crtl/src/stdio.c, three read paths, took the -errno that __pxx_read
returns only as "failed":
- __crtl_rfill (buffered fread, fgetc, fgets): set err, not errno;
- fread's direct loop (unbuffered): the same;
- fgetc unbuffered: set the END-OF-FILE flag for an error, and no errno.

Fix: each sets errno = -r and the error flag, as read() in unistd.c does; an
unbuffered fgetc tells an error (err) from end-of-file (eof).

Test: c_crtl_a_failed_stream_read_sets_errno (empty O_NONBLOCK pipe; output
the same as gcc/glibc's).
