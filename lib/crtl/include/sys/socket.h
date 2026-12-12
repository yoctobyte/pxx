/* SPDX-License-Identifier: Zlib */
#ifndef PXX_CRTL_SYS_SOCKET_H
#define PXX_CRTL_SYS_SOCKET_H 1

#include <stddef.h>
#include <sys/types.h>

#include <sys/_types.h>
typedef __socklen_t socklen_t;
/* glibc's marker for "socklen_t is typedef'd". Portable code (enet's unix.c)
   tests it before supplying its own `typedef int socklen_t`, which conflicts
   with this unsigned one. */
#define __socklen_t_defined 1
typedef unsigned short sa_family_t;

struct sockaddr {
  sa_family_t sa_family;
  char sa_data[14];
};

/* struct sockaddr_storage: big enough and aligned enough for ANY address
   family, for code that does not know in advance which one accept() will
   return (dropbear's tcp-accept.c and svr-main.c). 128 bytes, aligned like a
   long, with ss_family first: glibc's layout and the kernel's
   __kernel_sockaddr_storage. */
struct sockaddr_storage {
  sa_family_t ss_family;
  char __ss_padding[128 - sizeof(sa_family_t) - sizeof(unsigned long)];
  unsigned long __ss_align;
};

/* listen() backlog ceiling; glibc's value. enet's unix.c uses it. */
#define SOMAXCONN 4096

#define AF_UNSPEC 0
#define AF_UNIX 1        /* == AF_LOCAL; busybox names it AF_UNIX */
#define AF_LOCAL AF_UNIX
#define AF_INET 2
#define AF_INET6 10

#define AF_NETLINK 16
#define AF_PACKET 17
/* every other Linux family (uapi linux/socket.h, glibc bits/socket.h):
   systemd builds its name table from the whole list */
#define AF_FILE AF_LOCAL
#define AF_ROUTE AF_NETLINK
#define AF_AX25 3
#define AF_IPX 4
#define AF_APPLETALK 5
#define AF_NETROM 6
#define AF_BRIDGE 7
#define AF_ATMPVC 8
#define AF_X25 9
#define AF_ROSE 11
#define AF_DECnet 12
#define AF_NETBEUI 13
#define AF_SECURITY 14
#define AF_KEY 15
#define AF_ASH 18
#define AF_ECONET 19
#define AF_ATMSVC 20
#define AF_RDS 21
#define AF_SNA 22
#define AF_IRDA 23
#define AF_PPPOX 24
#define AF_WANPIPE 25
#define AF_LLC 26
#define AF_IB 27
#define AF_MPLS 28
#define AF_CAN 29
#define AF_TIPC 30
#define AF_BLUETOOTH 31
#define AF_IUCV 32
#define AF_RXRPC 33
#define AF_ISDN 34
#define AF_PHONET 35
#define AF_IEEE802154 36
#define AF_CAIF 37
#define AF_ALG 38
#define AF_NFC 39
#define AF_VSOCK 40
#define AF_KCM 41
#define AF_QIPCRTR 42
#define AF_SMC 43
#define AF_XDP 44
#define AF_MCTP 45
/* one past the highest family the kernel knows (glibc's PF_MAX, Linux 6.x):
   dhcpcd sizes per-family tables with it */
#define AF_MAX 46

#define PF_UNSPEC AF_UNSPEC
#define PF_UNIX AF_UNIX
#define PF_LOCAL AF_LOCAL
#define PF_INET AF_INET
#define PF_INET6 AF_INET6
#define PF_NETLINK AF_NETLINK
#define PF_PACKET AF_PACKET
#define PF_FILE AF_FILE
#define PF_ROUTE AF_ROUTE
#define PF_AX25 AF_AX25
#define PF_IPX AF_IPX
#define PF_APPLETALK AF_APPLETALK
#define PF_NETROM AF_NETROM
#define PF_BRIDGE AF_BRIDGE
#define PF_ATMPVC AF_ATMPVC
#define PF_X25 AF_X25
#define PF_ROSE AF_ROSE
#define PF_DECnet AF_DECnet
#define PF_NETBEUI AF_NETBEUI
#define PF_SECURITY AF_SECURITY
#define PF_KEY AF_KEY
#define PF_ASH AF_ASH
#define PF_ECONET AF_ECONET
#define PF_ATMSVC AF_ATMSVC
#define PF_RDS AF_RDS
#define PF_SNA AF_SNA
#define PF_IRDA AF_IRDA
#define PF_PPPOX AF_PPPOX
#define PF_WANPIPE AF_WANPIPE
#define PF_LLC AF_LLC
#define PF_IB AF_IB
#define PF_MPLS AF_MPLS
#define PF_CAN AF_CAN
#define PF_TIPC AF_TIPC
#define PF_BLUETOOTH AF_BLUETOOTH
#define PF_IUCV AF_IUCV
#define PF_RXRPC AF_RXRPC
#define PF_ISDN AF_ISDN
#define PF_PHONET AF_PHONET
#define PF_IEEE802154 AF_IEEE802154
#define PF_CAIF AF_CAIF
#define PF_ALG AF_ALG
#define PF_NFC AF_NFC
#define PF_VSOCK AF_VSOCK
#define PF_KCM AF_KCM
#define PF_QIPCRTR AF_QIPCRTR
#define PF_SMC AF_SMC
#define PF_XDP AF_XDP
#define PF_MCTP AF_MCTP
#define PF_MAX AF_MAX

#define SOCK_STREAM 1
#define SOCK_DGRAM 2
#define SOCK_RDM 4
#define SOCK_SEQPACKET 5
#define SOCK_DCCP 6
#define SOCK_RAW 3
#define SOCK_PACKET 10   /* obsolete linux-only type, still asked for */

/* Type-field FLAGS, or-ed into the type argument of socket()/socketpair()/
   accept4(). Same bit values as O_NONBLOCK and O_CLOEXEC because the kernel
   reuses them, and like those two they are NOT uniform: arm and arm64 keep
   asm-generic's O_NONBLOCK, so these are uniform on every target we build for
   and the split that <fcntl.h> needs does not apply here. */
#define SOCK_NONBLOCK 00004000
#define SOCK_CLOEXEC  02000000

#define SOL_SOCKET 1

/* THE OTHER setsockopt LEVELS, from this box's bits/socket.h. They matter more
   than they look: a missing one is not a compile error under pxx -- an
   undeclared identifier used as a value becomes 0 with a warning
   (bug-c-an-undeclared-identifier-used-as-a-value-is-a-warning-not-an-error) --
   and level 0 is SOL_IP, a real level that accepts real options. Measured
   2026-09-02: busybox's udhcp client compiled with SOL_PACKET, AF_PACKET and
   PF_PACKET all silently 0, which is a setsockopt on the IP level and a socket
   in AF_UNSPEC. Nothing about that fails at build time. */
#define SOL_IP 0
#define SOL_RAW 255
#define SOL_PACKET 263
#define SOL_NETLINK 270
/* SOL_TCP / SOL_UDP / SOL_IPV6 are NOT here. glibc puts each beside its own
   protocol (<netinet/tcp.h>, <netinet/udp.h>, <netinet/in.h>), nothing in this
   tree reaches for them, and a constant no call site passes is a promise this
   runtime has not been asked to keep -- the same rule the SO_ block above
   states. Adding one costs a line; getting its NUMBER wrong costs a silent
   setsockopt on the wrong level. */

/* SOL_PACKET options (linux/if_packet.h). Only the ones a program in this
   tree reaches; the rest are absent for the reason the SO_ block above gives. */
#define PACKET_ADD_MEMBERSHIP 1
#define PACKET_DROP_MEMBERSHIP 2
#define PACKET_AUXDATA 8

/* THE SO_ NAMES, transcribed from this box's asm-generic/socket.h BY SCRIPT.
   Eighty-one numbers is the population where one recalled digit sets a
   DIFFERENT option, and setsockopt does not reject an unknown-to-you-but-real
   name -- SO_BROADCAST(6) mistyped as SO_DONTROUTE(5) succeeds and the
   broadcast send then fails much later with EACCES.

   asm-generic is the table every target pxx builds for uses; only alpha,
   mips, parisc and sparc renumber these, and pxx targets none of them. Five of
   these names were here already, hand-written and correct; the rest were
   simply absent, so SO_BROADCAST in libbb/xconnect.c became an undeclared
   identifier treated as 0 -- which is not an option at all, and setsockopt
   would have been asked to set option zero.

   The _OLD/_NEW pairs are the kernel's own y2038 split; SO_RCVTIMEO and
   SO_SNDTIMEO below resolve to whichever the target's word size wants, as
   glibc does. */
#define SO_DEBUG                         1
#define SO_REUSEADDR                     2
#define SO_TYPE                          3
#define SO_ERROR                         4
#define SO_DONTROUTE                     5
#define SO_BROADCAST                     6
#define SO_SNDBUF                        7
#define SO_RCVBUF                        8
#define SO_SNDBUFFORCE                   32
#define SO_RCVBUFFORCE                   33
#define SO_KEEPALIVE                     9
#define SO_OOBINLINE                     10
#define SO_NO_CHECK                      11
#define SO_PRIORITY                      12
#define SO_LINGER                        13
/* SO_LINGER's option value, glibc's layout (libuv's tcp.c) */
struct linger { int l_onoff; int l_linger; };
#define SO_BSDCOMPAT                     14
#define SO_REUSEPORT                     15
#define SO_PASSCRED                      16
#define SO_PEERCRED                      17
#define SO_RCVLOWAT                      18
#define SO_SNDLOWAT                      19
#define SO_RCVTIMEO_OLD                  20
#define SO_SNDTIMEO_OLD                  21
#define SO_SECURITY_AUTHENTICATION       22
#define SO_SECURITY_ENCRYPTION_TRANSPORT 23
#define SO_SECURITY_ENCRYPTION_NETWORK   24
#define SO_BINDTODEVICE                  25
#define SO_ATTACH_FILTER                 26
#define SO_DETACH_FILTER                 27
#define SO_PEERNAME                      28
#define SO_ACCEPTCONN                    30
#define SO_PEERSEC                       31
#define SO_PASSSEC                       34
#define SO_MARK                          36
#define SO_PROTOCOL                      38
#define SO_DOMAIN                        39
#define SO_RXQ_OVFL                      40
#define SO_WIFI_STATUS                   41
#define SO_PEEK_OFF                      42
#define SO_NOFCS                         43
#define SO_LOCK_FILTER                   44
#define SO_SELECT_ERR_QUEUE              45
#define SO_BUSY_POLL                     46
#define SO_MAX_PACING_RATE               47
#define SO_BPF_EXTENSIONS                48
#define SO_INCOMING_CPU                  49
#define SO_ATTACH_BPF                    50
#define SO_ATTACH_REUSEPORT_CBPF         51
#define SO_ATTACH_REUSEPORT_EBPF         52
#define SO_CNX_ADVICE                    53
#define SO_MEMINFO                       55
#define SO_INCOMING_NAPI_ID              56
#define SO_COOKIE                        57
#define SO_PEERGROUPS                    59
#define SO_ZEROCOPY                      60
#define SO_TXTIME                        61
#define SO_BINDTOIFINDEX                 62
#define SO_TIMESTAMP_OLD                 29
#define SO_TIMESTAMPNS_OLD               35
#define SO_TIMESTAMPING_OLD              37
#define SO_TIMESTAMP_NEW                 63
#define SO_TIMESTAMPNS_NEW               64
#define SO_TIMESTAMPING_NEW              65
#define SO_RCVTIMEO_NEW                  66
#define SO_SNDTIMEO_NEW                  67
#define SO_DETACH_REUSEPORT_BPF          68
#define SO_PREFER_BUSY_POLL              69
#define SO_BUSY_POLL_BUDGET              70
#define SO_NETNS_COOKIE                  71
#define SO_BUF_LOCK                      72
#define SO_RESERVE_MEM                   73
#define SO_TXREHASH                      74
#define SO_RCVMARK                       75
#define SO_PASSPIDFD                     76
#define SO_PEERPIDFD                     77
#define SO_DEVMEM_LINEAR                 78
#define SO_DEVMEM_DMABUF                 79
#define SO_DEVMEM_DONTNEED               80
#define SO_RCVPRIORITY                   82
#define SO_PASSRIGHTS                    83
#define SO_INQ                           84

/* The y2038 aliases. On a 64-bit target the _OLD forms already carry a 64-bit
   timeval, so they ARE the current ones; on a 32-bit target the kernel offers
   _NEW for the 64-bit struct. This runtime marshals timeouts as native words,
   so it follows the same rule glibc does. */
#if defined(__LP64__) || defined(_LP64)
# define SO_RCVTIMEO SO_RCVTIMEO_OLD
# define SO_SNDTIMEO SO_SNDTIMEO_OLD
# define SO_TIMESTAMP SO_TIMESTAMP_OLD
#else
# define SO_RCVTIMEO SO_RCVTIMEO_NEW
# define SO_SNDTIMEO SO_SNDTIMEO_NEW
# define SO_TIMESTAMP SO_TIMESTAMP_NEW
#endif

/* Linux's values. FOUR OF THESE NOW REACH THE KERNEL and one still does not:
   send/recv/sendto/recvfrom carry OOB, PEEK, DONTWAIT and WAITALL through to
   the syscall, and NOSIGNAL is accepted because the PAL sets it on every send
   anyway. They were ALL discarded until 2026-09-04 -- see the `(void)flags'
   note in src/netinet/in.c.
   MSG_TRUNC IS DECLARED AND NOT CARRIED, and a call passing it now answers
   -1/EINVAL rather than succeeding with the flag dropped. That is the louder
   of the two wrong answers on purpose: a silent drop is what made the peek bug
   invisible for as long as it existed. Nothing in this tree passes it.
   MSG_DONTROUTE is the same: declared (micropython publishes it as
   socket.MSG_DONTROUTE), not carried, and a call passing it is EINVAL. */
#define MSG_OOB 1
#define MSG_PEEK 2
#define MSG_DONTROUTE 4
#define MSG_TRUNC 0x20
#define MSG_DONTWAIT 0x40
#define MSG_WAITALL 0x100
#define MSG_NOSIGNAL 0x4000
/* recvmsg's reported and requested flags, Linux's values */
#define MSG_CTRUNC 8
#define MSG_EOR 0x80
#define MSG_CMSG_CLOEXEC 0x40000000
#define MSG_WAITFORONE   0x10000
#define MSG_BATCH        0x40000
#define MSG_ZEROCOPY     0x4000000
/* the socket's error queue (TX status, timestamps): wpa_supplicant's nl80211
   driver reads its control-port frames' TX status with it. Only the real
   recvmsg (64-bit Linux, netinet/in.c) carries it; Linux's value, measured. */
#define MSG_ERRQUEUE     0x2000
#define MSG_MAXIOVLEN 16

/* Scatter/gather I/O. struct iovec USED to be defined here, with a comment
   saying it had "the sys/uio.h shape"; that was true and it was the wrong
   place, because a program including only <sys/uio.h> then got no iovec at
   all. It lives in <sys/uio.h> now -- one definition, included from here the
   way glibc's <sys/socket.h> includes it. */
#include <sys/uio.h>

struct msghdr {
  void *msg_name;
  socklen_t msg_namelen;
  struct iovec *msg_iov;
  size_t msg_iovlen;
  void *msg_control;
  size_t msg_controllen;
  int msg_flags;
};

/* ANCILLARY DATA -- struct cmsghdr and the CMSG_* walkers.
 *
 * busybox's udhcp client reads SOL_PACKET/PACKET_AUXDATA off a recvmsg control
 * buffer and could not be compiled without them; nothing else in this runtime
 * had needed a control message before.
 *
 * cmsg_len is size_t, NOT socklen_t. POSIX says socklen_t and glibc uses
 * size_t on 64-bit Linux, and the kernel writes the field -- so the wrong one
 * here does not produce a slower program, it produces a walker that reads the
 * length out of the top half of a 64-bit field. Verified against glibc:
 * sizeof(struct cmsghdr) == 16 and CMSG_DATA at offset 16 on x86-64,
 * 12 and 12 on i386.
 *
 * The macros are glibc's, spelled out rather than approximated. CMSG_LEN and
 * CMSG_SPACE differ ONLY in whether the payload is aligned -- LEN is what goes
 * in cmsg_len (header, aligned, plus the exact payload), SPACE is what the
 * buffer must hold (both aligned). Swapping them compiles, runs, and truncates
 * the last control message. */
struct cmsghdr {
  size_t cmsg_len;
  int    cmsg_level;
  int    cmsg_type;
};

#define CMSG_ALIGN(len) \
  (((len) + sizeof(size_t) - 1) & (size_t)~(sizeof(size_t) - 1))
#define CMSG_DATA(cmsg)  ((unsigned char *)((struct cmsghdr *)(cmsg) + 1))
#define CMSG_LEN(len)    (CMSG_ALIGN(sizeof(struct cmsghdr)) + (len))
#define CMSG_SPACE(len)  (CMSG_ALIGN(len) + CMSG_ALIGN(sizeof(struct cmsghdr)))
#define CMSG_FIRSTHDR(mhdr) \
  ((size_t)(mhdr)->msg_controllen >= sizeof(struct cmsghdr) \
     ? (struct cmsghdr *)(mhdr)->msg_control : (struct cmsghdr *)0)
/* Padding between a message's payload and the next header. glibc exports this
   as __CMSG_PADDING and __cmsg_nxthdr is written in terms of it; kept because
   the alternative spelling (CMSG_ALIGN(len) - len) is the same value written
   twice. */
#define __CMSG_PADDING(len) \
  ((sizeof(size_t) - ((len) & (sizeof(size_t) - 1))) & (sizeof(size_t) - 1))

/* A FUNCTION, as in glibc, and for the reason glibc gives: the bounds check
   below reads `cmsg->cmsg_len' three times and `mhdr' twice, and a macro doing
   that re-evaluates both. */
struct cmsghdr *__cmsg_nxthdr(struct msghdr *mhdr, struct cmsghdr *cmsg);
#define CMSG_NXTHDR(mhdr, cmsg) __cmsg_nxthdr(mhdr, cmsg)

/* control message types at SOL_SOCKET: descriptor passing and credentials */
#define SCM_RIGHTS 1
#define SCM_CREDENTIALS 2
/* a frame's WiFi TX status on the error queue, after SO_WIFI_STATUS:
   wpa_supplicant's nl80211 driver. Linux spells it as the option's number. */
#define SCM_WIFI_STATUS SO_WIFI_STATUS
struct ucred {
  int pid;
  unsigned int uid;
  unsigned int gid;
};

#define SHUT_RD 0
#define SHUT_WR 1
#define SHUT_RDWR 2

int socket(int domain, int type, int protocol);
int bind(int sockfd, const struct sockaddr *addr, socklen_t addrlen);
int connect(int sockfd, const struct sockaddr *addr, socklen_t addrlen);
int listen(int sockfd, int backlog);
int accept(int sockfd, struct sockaddr *addr, socklen_t *addrlen);
int accept4(int sockfd, struct sockaddr *addr, socklen_t *addrlen, int flags);
ssize_t send(int sockfd, const void *buf, size_t len, int flags);
ssize_t recv(int sockfd, void *buf, size_t len, int flags);
ssize_t sendto(int sockfd, const void *buf, size_t len, int flags,
               const struct sockaddr *dest_addr, socklen_t addrlen);
ssize_t recvfrom(int sockfd, void *buf, size_t len, int flags,
                 struct sockaddr *src_addr, socklen_t *addrlen);
int shutdown(int sockfd, int how);
int setsockopt(int sockfd, int level, int optname, const void *optval, socklen_t optlen);
int getsockopt(int sockfd, int level, int optname, void *optval, socklen_t *optlen);
int getsockname(int sockfd, struct sockaddr *addr, socklen_t *addrlen);
/* getpeername(2). Same shape as getsockname and, like it, IPv4 only for now:
   the PAL entry behind it parses an AF_INET sockaddr, so a v6 peer comes back
   as 0.0.0.0:0 rather than as an error. That limit is the socket layer's, not
   this declaration's. */
int getpeername(int sockfd, struct sockaddr *addr, socklen_t *addrlen);
ssize_t sendmsg(int sockfd, const struct msghdr *msg, int flags);
ssize_t recvmsg(int sockfd, struct msghdr *msg, int flags);
int socketpair(int domain, int type, int protocol, int sv[2]);
/* sendmmsg/recvmmsg(2): several messages per call; msg_len is each one's
   byte count. umbrella-rainyday-user-unit-tests-built-by-pxx */
struct mmsghdr {
  struct msghdr msg_hdr;
  unsigned int  msg_len;
};
struct timespec;
int sendmmsg(int sockfd, struct mmsghdr *msgvec, unsigned int vlen, int flags);
int recvmmsg(int sockfd, struct mmsghdr *msgvec, unsigned int vlen, int flags,
             struct timespec *timeout);

#endif
