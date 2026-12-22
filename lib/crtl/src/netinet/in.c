/* SPDX-License-Identifier: Zlib */
/*
 * C runtime: BSD socket veneer over the Pascal PAL.
 *
 * IPv4 first: C sees normal sockaddr_in in network byte order; this file
 * converts to the PAL's host-order IPv4 address/port primitives.
 *
 * WHY IT LIVES UNDER netinet/ AND NOT sys/, despite implementing <sys/socket.h>.
 * crtl auto-pulls src/<x>.c when <x.h> completes. As src/sys/socket.c this file
 * was pulled the moment <sys/socket.h> finished — which is BEFORE
 * <netinet/in.h> (whose first act is to include <sys/socket.h>) has defined
 * in_addr_t and struct sockaddr_in, and too late to pull them, since that
 * header's guard is already set. Here it is pulled when <netinet/in.h>
 * completes, with every type it needs in scope.
 *
 * As src/socket.c — where it used to be — NO header mapped to it at all
 * (src/arpa/inet.c, src/netinet/in.c and src/sys/socket.c all did not exist),
 * so it was never pulled, every prototype stayed external, and calls fell back
 * to glibc dynamic imports. That worked on glibc and broke everywhere else:
 * bug-cfront-spurious-dt-needed-libc-with-no-imports.
 *
 * src/sys/socket.c is now a small shim that reaches this file for programs
 * including only <sys/socket.h>; see the comment there for why it has to test
 * the guard rather than include unconditionally.
 */

#include <errno.h>
#include <stdio.h>   /* snprintf, for inet_ntoa */
#include <stdlib.h>  /* malloc/free/strtol, for the getaddrinfo result block */
#include <string.h>  /* memcpy/strlen/strncpy */
#include <stddef.h>
#include <stdint.h>
#include <sys/socket.h>
#include <sys/syscall.h>
#include <unistd.h>  /* syscall */
#include <fcntl.h>   /* accept4 without the raw syscall */
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <poll.h>

/* Where the socket calls below may go straight to the Linux call numbers:
   every hosted target. A non-Linux kernel takes them through its in-program
   Linux-ABI translator (BSD, NT, minix), which answers ENOSYS for a call it
   does not map. Not ESP (lwIP behind the PAL) and not wasm (WASI). This was
   `__SIZEOF_LONG__ == 8`, which left i386, arm32 and riscv32 Linux on the
   PAL's IPv4-only path, with socketpair an ENOSYS stub; crtl's msghdr and
   cmsghdr are written in size_t, so they are the ILP32 kernel layout too.
   bug-crtl-socketpair-and-real-sendmsg-are-64-bit-only */
#if !defined(__PXX_PLATFORM_ESP__) && !defined(__wasm__)
#define __CRTL_LINUX_NET_CALLS 1
#endif

extern int __pxx_socket(int domain, int kind, int proto);
extern int __pxx_setsockopt(int fd, int level, int optname, void *val, int len);
extern int __pxx_bind_ipv4(int fd, unsigned long host, int port);
extern int __pxx_connect_ipv4(int fd, unsigned long host, int port);
extern int __pxx_listen(int fd, int backlog);
extern int __pxx_accept_ipv4(int fd, unsigned long *outHost, int *outPort);
/* The trailing `flags' on these four is <sys/socket.h>'s MSG_* -- LINUX's
   numbers, converted to the PAL's own numbering inside the veneer. They took
   no flags argument at all until 2026-09-04, which is why the four wrappers
   below said `(void)flags;': there was nowhere to put it. */
extern long __pxx_send(int fd, const void *buf, int len, int flags);
extern long __pxx_recv(int fd, void *buf, int len, int flags);
extern long __pxx_sendto_ipv4(int fd, const void *buf, int len, unsigned long host, int port, int flags);
extern long __pxx_recvfrom_ipv4(int fd, void *buf, int len, unsigned long *outHost, int *outPort, int flags);
extern int __pxx_shutdown(int fd, int how);
extern int __pxx_socket_close(int fd);
extern int __pxx_getsockname_ipv4(int fd, unsigned long *outHost, int *outPort);
extern int __pxx_getpeername_ipv4(int fd, unsigned long *outHost, int *outPort);
extern int __pxx_getsockerror(int fd);

uint16_t htons(uint16_t v) { return (uint16_t)(((v & 0x00ffU) << 8) | ((v & 0xff00U) >> 8)); }
uint16_t ntohs(uint16_t v) { return htons(v); }
uint32_t htonl(uint32_t v) {
  return ((v & 0x000000ffUL) << 24) | ((v & 0x0000ff00UL) << 8) |
         ((v & 0x00ff0000UL) >> 8)  | ((v & 0xff000000UL) >> 24);
}
uint32_t ntohl(uint32_t v) { return htonl(v); }

static int __crtl_sock_fail(int rc) {
  if (rc < 0) {
    errno = -rc;
    return -1;
  }
  return rc;
}

static ssize_t __crtl_sock_fail_long(long rc) {
  if (rc < 0) {
    errno = (int)(-rc);
    return -1;
  }
  return (ssize_t)rc;
}

static int __crtl_sockaddr_in(const struct sockaddr *addr, unsigned long *host, int *port) {
  const struct sockaddr_in *in;
  if (!addr) { errno = EINVAL; return -1; }
  in = (const struct sockaddr_in *)addr;
  if (in->sin_family != AF_INET) { errno = EINVAL; return -1; }
  *host = (unsigned long)ntohl(in->sin_addr.s_addr);
  *port = (int)ntohs(in->sin_port);
  return 0;
}

static void __crtl_fill_sockaddr_in(struct sockaddr *addr, socklen_t *addrlen,
                                    unsigned long host, int port) {
  struct sockaddr_in *in;
  int i;
  if (!addr) return;
  in = (struct sockaddr_in *)addr;
  in->sin_family = AF_INET;
  in->sin_port = htons((uint16_t)port);
  in->sin_addr.s_addr = htonl((uint32_t)host);
  /* the 8 pad bytes after sin_addr, by offset: when the kernel's <linux/in.h>
     came first the member is __pad, and its `#define sin_zero __pad` is not
     in scope here (systemd) */
  for (i = 8; i < (int)sizeof(struct sockaddr_in); i++) ((unsigned char *)in)[i] = 0;
  if (addrlen) *addrlen = sizeof(struct sockaddr_in);
}

/* EVERY FAMILY BUT AF_INET GOES TO THE KERNEL AS IT IS. The PAL entries
   below are IPv4-shaped (host, port), so a sockaddr_nl (busybox ip), a
   sockaddr_ll (udhcpc), a sockaddr_un or a sockaddr_in6 used to be refused
   with EINVAL before any system call. On 64-bit targets with the Linux call
   numbers (the same test as the real sendmsg below) bind, connect and sendto
   pass the caller's address and length through, and accept, recvfrom,
   getsockname and getpeername hand the kernel the caller's buffer. The OS
   translators (BSD, NT) take these numbers as they take the PAL's own.
   AF_INET keeps the PAL path (flag translation, MSG_NOSIGNAL). accept and
   recvfrom with an address ask the socket's family first (one getsockname);
   without an address they take the PAL path. i386 and the 32-bit embedded
   targets (ESP, wasm) keep the IPv4-only behaviour. */
#if defined(SYS_bind) && defined(SYS_connect) && defined(SYS_sendto) && \
    defined(SYS_recvfrom) && defined(SYS_getsockname) && defined(SYS_getpeername) && \
    defined(SYS_accept4) && defined(__CRTL_LINUX_NET_CALLS)
#define __CRTL_RAW_SOCKADDR 1
static int __crtl_sock_family(int sockfd) {
  struct sockaddr_storage ss;
  socklen_t len = sizeof(ss);
  ss.ss_family = AF_UNSPEC;
  if (syscall(SYS_getsockname, (long)sockfd, (long)&ss, (long)&len) < 0) return -1;
  return ss.ss_family;
}
#endif

int socket(int domain, int type, int protocol) {
  return __crtl_sock_fail(__pxx_socket(domain, type, protocol));
}

int bind(int sockfd, const struct sockaddr *addr, socklen_t addrlen) {
  unsigned long host;
  int port;
#ifdef __CRTL_RAW_SOCKADDR
  if (addr && addr->sa_family != AF_INET)
    return (int)syscall(SYS_bind, (long)sockfd, (long)addr, (long)addrlen);
#endif
  (void)addrlen;
  if (__crtl_sockaddr_in(addr, &host, &port) < 0) return -1;
  return __crtl_sock_fail(__pxx_bind_ipv4(sockfd, host, port));
}

int connect(int sockfd, const struct sockaddr *addr, socklen_t addrlen) {
  unsigned long host;
  int port;
#ifdef __CRTL_RAW_SOCKADDR
  if (addr && addr->sa_family != AF_INET)
    return (int)syscall(SYS_connect, (long)sockfd, (long)addr, (long)addrlen);
#endif
  (void)addrlen;
  if (__crtl_sockaddr_in(addr, &host, &port) < 0) return -1;
  return __crtl_sock_fail(__pxx_connect_ipv4(sockfd, host, port));
}

int listen(int sockfd, int backlog) {
  return __crtl_sock_fail(__pxx_listen(sockfd, backlog));
}

int accept(int sockfd, struct sockaddr *addr, socklen_t *addrlen) {
  unsigned long host;
  int port;
  int fd;
#ifdef __CRTL_RAW_SOCKADDR
  if (addr && addrlen) {
    int fam = __crtl_sock_family(sockfd);
    if (fam >= 0 && fam != AF_INET)
      return (int)syscall(SYS_accept4, (long)sockfd, (long)addr, (long)addrlen, 0L);
  }
#endif
  fd = __pxx_accept_ipv4(sockfd, &host, &port);
  if (fd < 0) return __crtl_sock_fail(fd);
  __crtl_fill_sockaddr_in(addr, addrlen, host, port);
  return fd;
}

/* accept4: accept, with SOCK_CLOEXEC / SOCK_NONBLOCK set on the new socket.
   Where the raw socket syscalls are used (64-bit Linux) it IS the syscall, so
   the flags are set atomically and every family's address comes back; curl's
   cf-socket.c calls it. Elsewhere: accept, then the two fcntl()s -- not
   atomic against a concurrent fork+exec, the one thing the call exists for,
   but the flags end up set. Unknown flags are EINVAL, as the kernel says. */
int accept4(int sockfd, struct sockaddr *addr, socklen_t *addrlen, int flags) {
  if (flags & ~(SOCK_CLOEXEC | SOCK_NONBLOCK)) { errno = EINVAL; return -1; }
  if (flags == 0) return accept(sockfd, addr, addrlen);
#ifdef __CRTL_RAW_SOCKADDR
  {
    long r = syscall(SYS_accept4, (long)sockfd, (long)addr, (long)addrlen, (long)flags);
    return (int)r;
  }
#else
  int fd = accept(sockfd, addr, addrlen);
  if (fd < 0) return fd;
  if ((flags & SOCK_CLOEXEC) && fcntl(fd, F_SETFD, FD_CLOEXEC) < 0) goto bad;
  if (flags & SOCK_NONBLOCK) {
    int fl = fcntl(fd, F_GETFL);
    if (fl < 0 || fcntl(fd, F_SETFL, fl | O_NONBLOCK) < 0) goto bad;
  }
  return fd;
bad:
  { int e = errno; close(fd); errno = e; }
  return -1;
#endif
}

/* THE `(void)flags' THAT USED TO STAND HERE WAS THE BUG, AND IT LOOKED LIKE
   TIDINESS. Discarding the argument made MSG_PEEK a silent no-op: the first
   peek CONSUMED the bytes and a second one blocked forever waiting for data
   that had already been read. A caller doing the standard "peek at the header,
   then read the whole message" deadlocked, so the wrong answer was a hang, not
   a wrong value. The Pascal side of the same defect is
   bug-b-fprecv-and-fpsend-silently-discard-their-flags-argument; that ticket
   named only fpRecv/fpSend, and these four had it too, from the same cause. */
/* send and sendto with the CALLER'S flags, straight to sendto(2), where the
   target has the Linux call numbers (as sendmsg below).
   The PAL's PalSend adds MSG_NOSIGNAL to every send, by design for Pascal
   sockets. A C program asks for that itself: without it, a write to a
   closed peer must raise SIGPIPE, as glibc's send does (Rainyday's
   sigpipetest). umbrella-rainyday-user-unit-tests-built-by-pxx */
#if defined(SYS_sendto) && defined(__CRTL_LINUX_NET_CALLS)
#define __CRTL_RAW_SEND 1
#endif

ssize_t send(int sockfd, const void *buf, size_t len, int flags) {
#ifdef __CRTL_RAW_SEND
  return (ssize_t)syscall(SYS_sendto, (long)sockfd, (long)buf, (long)len, (long)flags, 0L, 0L);
#endif
  return __crtl_sock_fail_long(__pxx_send(sockfd, buf, (int)len, flags));
}

ssize_t recv(int sockfd, void *buf, size_t len, int flags) {
  return __crtl_sock_fail_long(__pxx_recv(sockfd, buf, (int)len, flags));
}

ssize_t sendto(int sockfd, const void *buf, size_t len, int flags,
               const struct sockaddr *dest_addr, socklen_t addrlen) {
  unsigned long host;
  int port;
#ifdef __CRTL_RAW_SEND
  return (ssize_t)syscall(SYS_sendto, (long)sockfd, (long)buf, (long)len, (long)flags,
                          (long)dest_addr, (long)addrlen);
#endif
  /* no address: send(2) (a connected socket), as POSIX says */
  if (!dest_addr) return __crtl_sock_fail_long(__pxx_send(sockfd, buf, (int)len, flags));
#ifdef __CRTL_RAW_SOCKADDR
  if (dest_addr->sa_family != AF_INET)
    return (ssize_t)syscall(SYS_sendto, (long)sockfd, (long)buf, (long)len, (long)flags,
                            (long)dest_addr, (long)addrlen);
#endif
  (void)addrlen;
  if (__crtl_sockaddr_in(dest_addr, &host, &port) < 0) return -1;
  return __crtl_sock_fail_long(__pxx_sendto_ipv4(sockfd, buf, (int)len, host, port, flags));
}

ssize_t recvfrom(int sockfd, void *buf, size_t len, int flags,
                 struct sockaddr *src_addr, socklen_t *addrlen) {
  unsigned long host;
  int port;
  long rc;
#ifdef __CRTL_RAW_SOCKADDR
  if (src_addr && addrlen) {
    int fam = __crtl_sock_family(sockfd);
    if (fam >= 0 && fam != AF_INET)
      return (ssize_t)syscall(SYS_recvfrom, (long)sockfd, (long)buf, (long)len, (long)flags,
                              (long)src_addr, (long)addrlen);
  }
#endif
  rc = __pxx_recvfrom_ipv4(sockfd, buf, (int)len, &host, &port, flags);
  if (rc < 0) return __crtl_sock_fail_long(rc);
  __crtl_fill_sockaddr_in(src_addr, addrlen, host, port);
  return rc;
}

int shutdown(int sockfd, int how) {
  return __crtl_sock_fail(__pxx_shutdown(sockfd, how));
}

/* NO `close` here. POSIX has ONE close() over one fd namespace, and it is
   unistd.c's — this file used to define a second body that routed every close in
   the TU through __pxx_socket_close, so whether closing a regular FILE went to
   the file or the socket PAL entry depended on which module was pulled last.
   Found by the C duplicate-definition warning (bug-c-string-h-compiles-stdlib-c-
   twice). On POSIX the two are the same syscall (PalBackendSocketClose calls
   PalBackendClose), so unistd's close is correct for sockets too. On ESP-IDF
   they genuinely differ (lwip_close vs fclose) and neither single body can serve
   both without an fd registry — bug-b-crtl-esp-close-cannot-dispatch-socket-vs-file. */

int setsockopt(int sockfd, int level, int optname, const void *optval, socklen_t optlen) {
  return __crtl_sock_fail(__pxx_setsockopt(sockfd, level, optname, (void *)optval, (int)optlen));
}

/* getsockopt(2). 64-bit targets with the Linux call numbers ask the kernel
   for every option (SO_PEERCRED, SO_TYPE, SO_DOMAIN, SO_ACCEPTCONN, TCP_*,
   ...), as gcc+glibc does; the option numbers in <sys/socket.h> are Linux's.
   The other targets answer SO_ERROR alone, through the PAL. */
int getsockopt(int sockfd, int level, int optname, void *optval, socklen_t *optlen) {
  int err;
#if defined(__CRTL_RAW_SOCKADDR) && defined(SYS_getsockopt)
  return (int)syscall(SYS_getsockopt, (long)sockfd, (long)level, (long)optname,
                      (long)optval, (long)optlen);
#endif
  (void)level;
  if (optname != SO_ERROR || !optval || !optlen || *optlen < sizeof(int)) {
    errno = EINVAL;
    return -1;
  }
  err = __pxx_getsockerror(sockfd);
  if (err < 0) err = -err;
  *(int *)optval = err;
  *optlen = sizeof(int);
  return 0;
}

int getsockname(int sockfd, struct sockaddr *addr, socklen_t *addrlen) {
  unsigned long host;
  int port;
  int rc;
#ifdef __CRTL_RAW_SOCKADDR
  if (addr && addrlen)
    return (int)syscall(SYS_getsockname, (long)sockfd, (long)addr, (long)addrlen);
#endif
  rc = __pxx_getsockname_ipv4(sockfd, &host, &port);
  if (rc < 0) return __crtl_sock_fail(rc);
  __crtl_fill_sockaddr_in(addr, addrlen, host, port);
  return 0;
}

int getpeername(int sockfd, struct sockaddr *addr, socklen_t *addrlen) {
  unsigned long host;
  int port;
  int rc;
#ifdef __CRTL_RAW_SOCKADDR
  if (addr && addrlen)
    return (int)syscall(SYS_getpeername, (long)sockfd, (long)addr, (long)addrlen);
#endif
  rc = __pxx_getpeername_ipv4(sockfd, &host, &port);
  if (rc < 0) return __crtl_sock_fail(rc);
  __crtl_fill_sockaddr_in(addr, addrlen, host, port);
  return 0;
}

/* ---- textual IPv4 conversion (arpa/inet.h) -------------------------------- */
/* Pure string<->uint32 parsing — no resolver, no allocation. Added for the
   ENet candidate (game-library ladder); AF_INET only, matching the rest of
   this IPv4-only socket layer. */

/* inet_ntoa(3): the dotted quad for an address held BY VALUE.

   ONE STATIC BUFFER, invalidated by the next call, because that is glibc's
   contract and callers are written against it -- busybox's route.c prints one
   address per printf for exactly this reason. Returning a per-call buffer
   would be kinder and would also be a different function: code that saves the
   pointer and calls again expects the FIRST string to change, and some of it
   compares the two pointers.

   The bytes come out in NETWORK order, low byte first in memory, which is
   what makes this a memcpy-free read of s_addr rather than an ntohl. */
/* The two addresses <netinet/in.h> declares. They are DEFINED here rather than
   left as macros because programs take their address and compare against them
   by pointer; a macro-only spelling compiles and then links against nothing. */
const struct in6_addr in6addr_any = IN6ADDR_ANY_INIT;
const struct in6_addr in6addr_loopback = IN6ADDR_LOOPBACK_INIT;

char *inet_ntoa(struct in_addr in) {
  static char buf[16];
  const unsigned char *p = (const unsigned char *)&in.s_addr;
  snprintf(buf, sizeof buf, "%u.%u.%u.%u",
           (unsigned)p[0], (unsigned)p[1], (unsigned)p[2], (unsigned)p[3]);
  return buf;
}

int inet_aton(const char *s, struct in_addr *out) {
  unsigned long parts[4];
  int np = 0;
  if (!s || !out) return 0;
  for (;;) {
    unsigned long v = 0;
    int any = 0;
    while (*s >= '0' && *s <= '9') { v = v * 10UL + (unsigned long)(*s - '0'); s++; any = 1; if (v > 255UL) return 0; }
    if (!any || np >= 4) return 0;
    parts[np++] = v;
    if (*s == '.') { s++; continue; }
    break;
  }
  if (*s != 0 || np != 4) return 0;
  out->s_addr = htonl((uint32_t)((parts[0] << 24) | (parts[1] << 16) | (parts[2] << 8) | parts[3]));
  return 1;
}

in_addr_t inet_addr(const char *s) {
  struct in_addr a;
  if (!inet_aton(s, &a)) return 0xFFFFFFFFU;   /* INADDR_NONE */
  return a.s_addr;
}

/* ---- IPv6 presentation <-> binary -------------------------------------
   ADDED BECAUSE nslookup's AAAA BRANCH WAS DEAD WITHOUT IT, and dead in the
   worst way: inet_ntop(AF_INET6, ...) returned NULL, the caller printed its
   UNINITIALISED buffer, and what came out was the PREVIOUS record's IPv4
   address -- a plausible wrong answer with no error anywhere. The stale-stack
   read is why this is a bug rather than a missing feature.

   THE OUTPUT FORM IS RFC 5952 AND IT IS NOT A FREE CHOICE. Lowercase hex, no
   leading zeros, and the LONGEST run of zero groups replaced by "::" with the
   LEFTMOST winning a tie -- because two spellings of one address break every
   textual comparison a program does with them. The run must be at least two
   groups: "::" standing for a single zero group is legal to parse and illegal
   to emit, and glibc emits the same. */

static int inet_pton6(const char *src, unsigned char *dst) {
  unsigned char tmp[16], *tp, *endp, *colonp;
  const char *curtok;
  int ch, seen_xdigits;
  unsigned int val;

  memset(tp = tmp, 0, sizeof tmp);
  endp = tp + sizeof tmp;
  colonp = 0;
  if (*src == ':' && *++src != ':') return 0;
  curtok = src;
  seen_xdigits = 0;
  val = 0;
  while ((ch = *src++) != 0) {
    int digit = -1;
    if (ch >= '0' && ch <= '9') digit = ch - '0';
    else if (ch >= 'a' && ch <= 'f') digit = ch - 'a' + 10;
    else if (ch >= 'A' && ch <= 'F') digit = ch - 'A' + 10;
    if (digit >= 0) {
      val <<= 4;
      val |= (unsigned)digit;
      if (++seen_xdigits > 4) return 0;
      continue;
    }
    if (ch == ':') {
      curtok = src;
      if (!seen_xdigits) {
        if (colonp) return 0;      /* only one "::" is allowed */
        colonp = tp;
        continue;
      } else if (*src == '\0') {
        return 0;                  /* a trailing single ':' is not an address */
      }
      if (tp + 2 > endp) return 0;
      *tp++ = (unsigned char)(val >> 8);
      *tp++ = (unsigned char)(val & 0xff);
      seen_xdigits = 0;
      val = 0;
      continue;
    }
    /* A TRAILING DOTTED-QUAD IS PART OF THE SYNTAX, not a special case:
       "::ffff:192.0.2.1" is how an IPv4-mapped address is written. */
    if (ch == '.' && (tp + 4) <= endp) {
      struct in_addr v4;
      if (!inet_aton(curtok, &v4)) return 0;
      memcpy(tp, &v4.s_addr, 4);
      tp += 4;
      seen_xdigits = 0;
      break;
    }
    return 0;
  }
  if (seen_xdigits) {
    if (tp + 2 > endp) return 0;
    *tp++ = (unsigned char)(val >> 8);
    *tp++ = (unsigned char)(val & 0xff);
  }
  if (colonp != 0) {
    /* Slide everything after the "::" down to the end; the gap it leaves is
       already zero. A zero-length gap means the address was written with
       "::" where it was not needed, which is an error. */
    int n = (int)(tp - colonp), i;
    if (tp == endp) return 0;
    for (i = 1; i <= n; i++) {
      endp[-i] = colonp[n - i];
      colonp[n - i] = 0;
    }
    tp = endp;
  }
  if (tp != endp) return 0;
  memcpy(dst, tmp, 16);
  return 1;
}

static const char *inet_ntop6(const unsigned char *src, char *dst, socklen_t size) {
  char tmp[46], *tp;
  unsigned int words[8];
  int i, best = -1, bestlen = 0, cur = -1, curlen = 0;

  for (i = 0; i < 8; i++)
    words[i] = ((unsigned)src[i * 2] << 8) | (unsigned)src[i * 2 + 1];
  for (i = 0; i < 8; i++) {
    if (words[i] == 0) {
      if (cur < 0) { cur = i; curlen = 1; } else curlen++;
      /* `>' AND NOT `>=' IS WHAT MAKES THE LEFTMOST RUN WIN A TIE, which
         RFC 5952 requires and which is the whole reason two implementations
         can otherwise print one address two ways. */
      if (curlen > bestlen) { best = cur; bestlen = curlen; }
    } else {
      cur = -1; curlen = 0;
    }
  }
  if (bestlen < 2) { best = -1; bestlen = 0; }

  tp = tmp;
  for (i = 0; i < 8; i++) {
    if (best >= 0 && i >= best && i < best + bestlen) {
      if (i == best) *tp++ = ':';
      continue;
    }
    if (i != 0) *tp++ = ':';
    /* The last two groups print as a dotted quad for the v4-mapped and
       v4-compatible forms, which is what glibc does and what every tool that
       reads this output expects. */
    if (i == 6 && best == 0 &&
        (bestlen == 6 || (bestlen == 7 && words[7] != 0x0001) ||
         (bestlen == 5 && words[5] == 0xffff))) {
      const unsigned char *q = src + 12;
      int k;
      for (k = 0; k < 4; k++) {
        int o = q[k];
        if (o >= 100) *tp++ = (char)('0' + o / 100);
        if (o >= 10)  *tp++ = (char)('0' + (o / 10) % 10);
        *tp++ = (char)('0' + o % 10);
        if (k < 3) *tp++ = '.';
      }
      i = 7;
      break;
    }
    {
      static const char hex[] = "0123456789abcdef";
      unsigned int w = words[i];
      int started = 0, sh;
      for (sh = 12; sh >= 0; sh -= 4) {
        int d = (int)((w >> sh) & 0xf);
        if (d != 0 || started || sh == 0) { *tp++ = hex[d]; started = 1; }
      }
    }
  }
  if (best >= 0 && best + bestlen == 8) *tp++ = ':';
  *tp = '\0';
  if ((socklen_t)(tp - tmp + 1) > size) { errno = ENOSPC; return 0; }
  memcpy(dst, tmp, (size_t)(tp - tmp + 1));
  return dst;
}

int inet_pton(int af, const char *src, void *dst) {
  if (af == 2 /* AF_INET */)
    return inet_aton(src, (struct in_addr *)dst) ? 1 : 0;
  if (af == 10 /* AF_INET6 */)
    return inet_pton6(src, (unsigned char *)dst);
  /* AN UNKNOWN FAMILY IS -1 WITH EAFNOSUPPORT, NOT 0. The two answers mean
     different things -- 0 is "that string is not an address of this family"
     and -1 is "I do not know this family" -- and a caller that treats them
     alike reports a malformed address for a family it never supported. */
  errno = EAFNOSUPPORT;
  return -1;
}

const char *inet_ntop(int af, const void *src, char *dst, socklen_t size) {
  uint32_t v;
  int i, n = 0, o;
  char tmp[16];
  if (!src || !dst) { errno = EAFNOSUPPORT; return 0; }
  if (af == 10 /* AF_INET6 */) return inet_ntop6((const unsigned char *)src, dst, size);
  if (af != 2 /* AF_INET */) { errno = EAFNOSUPPORT; return 0; }
  v = ntohl(((const struct in_addr *)src)->s_addr);
  for (i = 3; i >= 0; i--) {
    o = (int)((v >> (i * 8)) & 0xFF);
    if (o >= 100) tmp[n++] = (char)('0' + o / 100);
    if (o >= 10)  tmp[n++] = (char)('0' + (o / 10) % 10);
    tmp[n++] = (char)('0' + o % 10);
    if (i > 0) tmp[n++] = '.';
  }
  if ((socklen_t)(n + 1) > size) { errno = ENOSPC; return 0; }
  for (i = 0; i < n; i++) dst[i] = tmp[i];
  dst[n] = 0;
  return dst;
}

/* gethostbyname: a dotted quad, else /etc/hosts then DNS (__pxx_resolve4 in
   src/netdb.c). IPv4 only; one static result, as POSIX allows. */
extern int __pxx_resolve4(const char *name, unsigned int *out, int max, char *canon);
#define PXX_MAXADDRS 8
static struct hostent pxx_he;
static char pxx_he_name[256];
static unsigned int pxx_he_addr[PXX_MAXADDRS];
static char *pxx_he_list[PXX_MAXADDRS + 1];
static char *pxx_he_alias[1];
struct hostent *gethostbyname(const char *name) {
  struct in_addr a;
  int n, i;
  if (!name) { h_errno = HOST_NOT_FOUND; return 0; }
  if (inet_pton(AF_INET, name, &a) == 1) {
    pxx_he_addr[0] = a.s_addr;
    n = 1;
    strncpy(pxx_he_name, name, sizeof pxx_he_name - 1);
    pxx_he_name[sizeof pxx_he_name - 1] = 0;
  } else {
    n = __pxx_resolve4(name, pxx_he_addr, PXX_MAXADDRS, pxx_he_name);
    if (n <= 0) return 0;                       /* h_errno set by the resolver */
    if (!pxx_he_name[0]) { strncpy(pxx_he_name, name, sizeof pxx_he_name - 1); pxx_he_name[sizeof pxx_he_name - 1] = 0; }
  }
  for (i = 0; i < n; i++) pxx_he_list[i] = (char *)&pxx_he_addr[i];
  pxx_he_list[n] = 0;
  pxx_he_alias[0] = 0;
  pxx_he.h_name = pxx_he_name;
  pxx_he.h_aliases = pxx_he_alias;
  pxx_he.h_addrtype = AF_INET;
  pxx_he.h_length = 4;
  pxx_he.h_addr_list = pxx_he_list;
  return &pxx_he;
}
struct hostent *gethostbyaddr(const void *addr, socklen_t len, int type) {
  (void)addr; (void)len; (void)type; return 0;
}

/* ---- getaddrinfo / getnameinfo -------------------------------------------
   A NAME is looked up in /etc/hosts, then DNS (__pxx_resolve4, src/netdb.c);
   AI_NUMERICHOST refuses one, as it should. Until 2026-11-26 this was
   NUMERIC ONLY and every name was EAI_NONAME, though the stub resolver was in
   the same runtime (bug-c-crtl-getaddrinfo-resolves-no-names). A reverse
   lookup still never happens. What has always worked is everything busybox's
   libbb/xconnect.c needs to reach an address it was handed literally: a dotted
   quad, a NULL node under AI_PASSIVE, a numeric or /etc/services port name,
   and the sockaddr-to-string direction.

   THE PREVIOUS BODY RETURNED EAI_NONAME FOR EVERYTHING while its comment said
   "callers that pass a dotted-quad node still resolve". The comment described
   the intent and the code never did it; the two disagreed and the comment was
   the one worth keeping, so this implements it. Anything that called
   getaddrinfo with an IP literal -- which is every busybox networking applet
   under `-n', and every one of them when given an address rather than a name
   -- got "bad address" from a resolver that had not looked.

   IPv4 ONLY. An AF_INET6 hint is EAI_FAMILY rather than a v6 sockaddr this
   socket layer could not then connect. Declaring the type is not a claim that
   it works, and returning a struct nothing can use would be exactly that. */

/* One malloc per result: the addrinfo, its sockaddr and its canonname live in
   a single block, so freeaddrinfo frees one pointer per node and cannot
   half-free a partially built list. */
struct pxx_ai_block {
  struct addrinfo ai;
  struct sockaddr_in sa;
  char canon[256];
};

static int ai_port(const char *service, const struct addrinfo *hints,
                   unsigned short *out) {
  const char *q;
  long v;
  struct servent *se;
  int numeric_only, dgram;

  *out = 0;
  if (!service || !*service) return 0;

  /* all digits -> a port number, whatever the flags say */
  for (q = service; *q; q++)
    if (*q < '0' || *q > '9') break;
  if (*q == 0) {
    v = strtol(service, 0, 10);
    if (v < 0 || v > 65535) return EAI_SERVICE;
    *out = (unsigned short)v;
    return 0;
  }

  numeric_only = hints && (hints->ai_flags & AI_NUMERICSERV);
  if (numeric_only) return EAI_NONAME;

  dgram = hints && hints->ai_socktype == SOCK_DGRAM;
  se = getservbyname(service, dgram ? "udp" : "tcp");
  if (!se) return EAI_SERVICE;
  /* s_port is ALREADY in network order -- see src/netdb.c. Converting it back
     here rather than storing it swapped is the one place this is easy to get
     wrong twice and have it cancel out. */
  *out = ntohs((unsigned short)se->s_port);
  return 0;
}

int getaddrinfo(const char *node, const char *service,
                const struct addrinfo *hints, struct addrinfo **res) {
  struct pxx_ai_block *b;
  struct addrinfo **tail;
  struct in_addr addr;
  unsigned short port;
  int fam, rc, n, k;
  unsigned int addrs[PXX_MAXADDRS];
  char canon[256];

  if (!res) return EAI_SYSTEM;
  *res = 0;
  if (!node && !service) return EAI_NONAME;

  fam = hints ? hints->ai_family : AF_UNSPEC;
  if (fam != AF_UNSPEC && fam != AF_INET) return EAI_FAMILY;

  rc = ai_port(service, hints, &port);
  if (rc != 0) return rc;

  if (!node) {
    /* AI_PASSIVE means "an address to bind to": the wildcard. Without it the
       caller wants a destination, and the destination for "no host" is the
       loopback -- that asymmetry is getaddrinfo's, not ours. */
    addr.s_addr = (hints && (hints->ai_flags & AI_PASSIVE))
                    ? htonl(INADDR_ANY) : htonl(INADDR_LOOPBACK);
  }
  canon[0] = 0;
  n = 1;
  addrs[0] = addr.s_addr;
  if (node && inet_pton(AF_INET, node, &addr) == 1) {
    addrs[0] = addr.s_addr;
  } else if (node) {
    if (hints && (hints->ai_flags & AI_NUMERICHOST)) return EAI_NONAME;
    n = __pxx_resolve4(node, addrs, PXX_MAXADDRS, canon);
    if (n <= 0) return EAI_NONAME;
  }

  tail = res;
  for (k = 0; k < n; k++) {
  b = (struct pxx_ai_block *)malloc(sizeof(*b));
  if (!b) { freeaddrinfo(*res); *res = 0; return EAI_MEMORY; }
  memset(b, 0, sizeof(*b));

  b->sa.sin_family = AF_INET;
  b->sa.sin_port = htons(port);
  b->sa.sin_addr.s_addr = addrs[k];

  b->ai.ai_family = AF_INET;
  b->ai.ai_socktype = hints ? hints->ai_socktype : 0;
  b->ai.ai_protocol = hints ? hints->ai_protocol : 0;
  b->ai.ai_flags = hints ? hints->ai_flags : 0;
  b->ai.ai_addrlen = (socklen_t)sizeof(b->sa);
  b->ai.ai_addr = (struct sockaddr *)&b->sa;
  b->ai.ai_next = 0;
  if (k == 0 && hints && (hints->ai_flags & AI_CANONNAME) && node) {
    /* The canonical name: what the lookup answered for, else (a numeric
       address) the node itself. Leaving it NULL makes a caller that prints
       it print nothing. Only the first result carries it, as glibc does. */
    strncpy(b->canon, canon[0] ? canon : node, sizeof(b->canon) - 1);
    b->ai.ai_canonname = b->canon;
  }
  *tail = &b->ai;
  tail = &b->ai.ai_next;
  }
  return 0;
}

void freeaddrinfo(struct addrinfo *res) {
  struct addrinfo *next;
  /* Every node in a list this file built is the head of its own block, so the
     addrinfo pointer IS the malloc pointer. A list from anywhere else would
     not be, which is why nothing else builds one. */
  while (res) {
    next = res->ai_next;
    free(res);
    res = next;
  }
}

const char *gai_strerror(int errcode) {
  switch (errcode) {
    case 0:             return "Success";
    case EAI_BADFLAGS:  return "Bad value for ai_flags";
    case EAI_NONAME:    return "Name or service not known";
    case EAI_AGAIN:     return "Temporary failure in name resolution";
    case EAI_FAIL:      return "Non-recoverable failure in name resolution";
    case EAI_FAMILY:    return "ai_family not supported";
    case EAI_SOCKTYPE:  return "ai_socktype not supported";
    case EAI_SERVICE:   return "Servname not supported for ai_socktype";
    case EAI_MEMORY:    return "Memory allocation failure";
    case EAI_SYSTEM:    return "System error";
    case EAI_OVERFLOW:  return "Argument buffer overflow";
    default:            return "Unknown error";
  }
}

int getnameinfo(const struct sockaddr *sa, socklen_t salen,
                char *host, socklen_t hostlen,
                char *serv, socklen_t servlen, int flags) {
  const struct sockaddr_in *in = (const struct sockaddr_in *)sa;
  char buf[INET_ADDRSTRLEN];
  struct servent *se;
  unsigned short port;
  size_t n;

  if (!sa) return EAI_FAMILY;
  if (sa->sa_family != AF_INET) return EAI_FAMILY;
  if (salen < (socklen_t)sizeof(struct sockaddr_in)) return EAI_FAMILY;

  if (host && hostlen > 0) {
    /* NI_NAMEREQD MUST FAIL. A caller that asked for a name and would rather
       have nothing than a number is asking a question this runtime cannot
       answer, and handing back the dotted quad answers a DIFFERENT question
       while looking like success -- busybox's xmalloc_sockaddr2host wants the
       NULL. */
    if (flags & NI_NAMEREQD) return EAI_NONAME;
    if (!inet_ntop(AF_INET, &in->sin_addr, buf, sizeof(buf))) return EAI_FAIL;
    n = strlen(buf);
    if (n + 1 > (size_t)hostlen) return EAI_OVERFLOW;
    memcpy(host, buf, n + 1);
  }

  if (serv && servlen > 0) {
    port = ntohs(in->sin_port);        /* for printing: host order */
    se = 0;
    /* getservbyport takes NETWORK order -- the same convention servent.s_port
       stores -- so the field goes in unconverted rather than round-tripped
       through `port'. Writing htons(ntohs(x)) here would be correct and would
       also read as if one of the two were the fix for something. */
    if (!(flags & NI_NUMERICSERV))
      se = getservbyport((int)in->sin_port, (flags & NI_DGRAM) ? "udp" : "tcp");
    if (se && se->s_name) {
      n = strlen(se->s_name);
      if (n + 1 > (size_t)servlen) return EAI_OVERFLOW;
      memcpy(serv, se->s_name, n + 1);
    } else {
      /* snprintf would be the obvious spelling, but it TRUNCATES, and a
         truncated port is a different port. Format into a local and check. */
      char pbuf[8];
      int k = 0, i;
      unsigned short v = port;
      if (v == 0) pbuf[k++] = '0';
      while (v) { pbuf[k++] = (char)('0' + v % 10); v = (unsigned short)(v / 10); }
      if ((size_t)k + 1 > (size_t)servlen) return EAI_OVERFLOW;
      for (i = 0; i < k; i++) serv[i] = pbuf[k - 1 - i];
      serv[k] = 0;
    }
  }
  return 0;
}

/* sendmsg/recvmsg over the PAL's single-buffer send/recv.

   ONE message is ONE call. The iovec is gathered into one buffer and sent
   once, and received once and scattered. Sending each fragment with its own
   send() is right for a stream and WRONG FOR A DATAGRAM: every fragment
   becomes a separate packet. msg_name is honoured: with an address it is
   sendto/recvfrom, and recvmsg reports the sender and sets msg_namelen.
   ENet builds every packet as a header iovec plus payload iovecs on an
   UNCONNECTED UDP socket, so the old version sent a 4-byte header with no
   destination (EDESTADDRREQ) and no peer ever connected.
   Control data is not carried by this fallback: msg_controllen comes back 0.
   Targets with the Linux call numbers use the REAL sendmsg/recvmsg
   instead (below), which carry control data -- SCM_RIGHTS descriptor passing
   (Nilix's nbd keeper), MSG_CMSG_CLOEXEC, MSG_CTRUNC -- and every flag, as
   pread/pwrite do in unistd.c. The other OS ABIs translate those numbers. */
#if defined(SYS_sendmsg) && defined(SYS_recvmsg) && defined(SYS_socketpair) && \
    defined(__CRTL_LINUX_NET_CALLS)
#define __CRTL_REAL_MSG 1
ssize_t sendmsg(int sockfd, const struct msghdr *msg, int flags) {
  return (ssize_t)syscall(SYS_sendmsg, (long)sockfd, (long)msg, (long)flags);
}

ssize_t recvmsg(int sockfd, struct msghdr *msg, int flags) {
  return (ssize_t)syscall(SYS_recvmsg, (long)sockfd, (long)msg, (long)flags);
}

int socketpair(int domain, int type, int protocol, int sv[2]) {
  return (int)syscall(SYS_socketpair, (long)domain, (long)type, (long)protocol, (long)sv);
}
#endif

#ifndef __CRTL_REAL_MSG
static size_t __crtl_iov_total(const struct msghdr *msg) {
  size_t k, n = 0;
  for (k = 0; k < msg->msg_iovlen; k++) n += msg->msg_iov[k].iov_len;
  return n;
}

ssize_t sendmsg(int sockfd, const struct msghdr *msg, int flags) {
  size_t k, n, off;
  char *buf;
  ssize_t r;
  if (!msg) { errno = EINVAL; return -1; }
  n = __crtl_iov_total(msg);
  if (msg->msg_iovlen == 1) buf = (char *)msg->msg_iov[0].iov_base;
  else {
    buf = (char *)malloc(n ? n : 1);
    if (!buf) { errno = ENOMEM; return -1; }
    for (k = 0, off = 0; k < msg->msg_iovlen; k++) {
      memcpy(buf + off, msg->msg_iov[k].iov_base, msg->msg_iov[k].iov_len);
      off += msg->msg_iov[k].iov_len;
    }
  }
  if (msg->msg_name)
    r = sendto(sockfd, buf, n, flags, (const struct sockaddr *)msg->msg_name,
               msg->msg_namelen);
  else
    r = send(sockfd, buf, n, flags);
  if (msg->msg_iovlen != 1) free(buf);
  return r;
}

ssize_t recvmsg(int sockfd, struct msghdr *msg, int flags) {
  size_t k, n, off, part;
  char *buf;
  ssize_t r;
  socklen_t alen;
  if (!msg) { errno = EINVAL; return -1; }
  n = __crtl_iov_total(msg);
  if (msg->msg_iovlen == 1) buf = (char *)msg->msg_iov[0].iov_base;
  else {
    buf = (char *)malloc(n ? n : 1);
    if (!buf) { errno = ENOMEM; return -1; }
  }
  if (msg->msg_name) {
    alen = msg->msg_namelen;
    r = recvfrom(sockfd, buf, n, flags, (struct sockaddr *)msg->msg_name, &alen);
    if (r >= 0) msg->msg_namelen = alen;
  } else
    r = recv(sockfd, buf, n, flags);
  if (msg->msg_iovlen != 1) {
    for (k = 0, off = 0; r > 0 && k < msg->msg_iovlen && off < (size_t)r; k++) {
      part = msg->msg_iov[k].iov_len;
      if (part > (size_t)r - off) part = (size_t)r - off;
      memcpy(msg->msg_iov[k].iov_base, buf + off, part);
      off += part;
    }
    free(buf);
  }
  msg->msg_controllen = 0;
  msg->msg_flags = 0;
  return r;
}

/* No socketpair without the real call: refused, not faked */
int socketpair(int domain, int type, int protocol, int sv[2]) {
  (void)domain; (void)type; (void)protocol; (void)sv;
  errno = ENOSYS;
  return -1;
}
#endif

/* (poll lives in poll.c, over the PAL's set poll. A second, "optimistic"
   poll here reported every fd ready and ignored the timeout; whichever copy
   a link took decided whether an event loop waited or spun.) */

/* sendmmsg/recvmmsg(2), the kernel's calls where crtl's msghdr is the
   kernel's (64-bit, as sendmsg above); elsewhere one sendmsg/recvmsg per
   entry, which is what the kernel does inside. umbrella-rainyday-user-unit-tests-built-by-pxx */
int sendmmsg(int sockfd, struct mmsghdr *msgvec, unsigned int vlen, int flags)
{
#if defined(__CRTL_REAL_MSG) && defined(SYS_sendmmsg)
  return (int)syscall(SYS_sendmmsg, (long)sockfd, (long)msgvec, (long)vlen, (long)flags);
#else
  unsigned int i;
  for (i = 0; i < vlen; i++) {
    ssize_t r = sendmsg(sockfd, &msgvec[i].msg_hdr, flags);
    if (r < 0) return i ? (int)i : -1;
    msgvec[i].msg_len = (unsigned int)r;
  }
  return (int)i;
#endif
}

int recvmmsg(int sockfd, struct mmsghdr *msgvec, unsigned int vlen, int flags,
             struct timespec *timeout)
{
#if defined(__CRTL_REAL_MSG) && defined(SYS_recvmmsg)
  return (int)syscall(SYS_recvmmsg, (long)sockfd, (long)msgvec, (long)vlen, (long)flags,
                      (long)timeout);
#else
  unsigned int i;
  (void)timeout;
  for (i = 0; i < vlen; i++) {
    ssize_t r = recvmsg(sockfd, &msgvec[i].msg_hdr, i ? (flags | MSG_DONTWAIT) : flags);
    if (r < 0) return i ? (int)i : -1;
    msgvec[i].msg_len = (unsigned int)r;
  }
  return (int)i;
#endif
}
