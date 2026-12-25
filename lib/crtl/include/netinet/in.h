/* SPDX-License-Identifier: Zlib */
#ifndef PXX_CRTL_NETINET_IN_H
#define PXX_CRTL_NETINET_IN_H 1

/* What this header defines, told to the kernel's <linux/libc-compat.h> (which
   <linux/in.h> and <linux/in6.h> include): with no __GLIBC__ it defines a
   struct or the IPPROTO_ enum only where its __UAPI_DEF_ guard is not set yet.
   glibc sets these in libc-compat.h's own glibc branch; crtl has to say so
   itself, or a program that includes both (systemd: <netinet/in.h>, then
   <linux/in6.h> through <linux/if_bridge.h>) gets the kernel's in6_addr,
   whose members are in6_u.u6_addr8, under crtl's s6_addr macros. */
/* Which kernel headers ran first. systemd's own override <netinet/in.h>
   includes <linux/in.h>, <linux/in6.h> and <linux/ipv6.h> and defines no
   structs of its own; this header can still arrive after them (crtl's
   <sys/socket.h> includes it), and then the kernel's structs stand. glibc
   does the same with __USE_KERNEL_IPV6_DEFS. */
/* The kernel's <linux/libc-compat.h> already ran (through <linux/if.h>,
   say) and decided the kernel owns these: then its <linux/in.h> and
   <linux/in6.h> are what defines them, so take them now, before this
   header's own would collide with them. */
#if defined(_LIBC_COMPAT_H) && !defined(_LINUX_IN_H) && __UAPI_DEF_IN_IPPROTO
#include <linux/in.h>
#endif
#if defined(_LIBC_COMPAT_H) && !defined(_LINUX_IN6_H) && __UAPI_DEF_IN6_ADDR
#include <linux/in6.h>
#endif
#ifdef _LINUX_IN_H
#define __PXX_KERNEL_IN 1
#endif
#ifdef _LINUX_IN6_H
#define __PXX_KERNEL_IN6 1
#endif
#ifdef _IPV6_H
#define __PXX_KERNEL_IPV6 1
#endif
#ifndef __UAPI_DEF_IN_ADDR
#define __UAPI_DEF_IN_ADDR       0
#endif
#ifndef __UAPI_DEF_IN_IPPROTO
#define __UAPI_DEF_IN_IPPROTO    0
#endif
#ifndef __UAPI_DEF_IN_PKTINFO
#define __UAPI_DEF_IN_PKTINFO    0
#endif
#ifndef __UAPI_DEF_IP_MREQ
#define __UAPI_DEF_IP_MREQ       0
#endif
#ifndef __UAPI_DEF_SOCKADDR_IN
#define __UAPI_DEF_SOCKADDR_IN   0
#endif
#ifndef __UAPI_DEF_IN_CLASS
#define __UAPI_DEF_IN_CLASS      0
#endif
#ifndef __UAPI_DEF_IN6_ADDR
#define __UAPI_DEF_IN6_ADDR      0
#endif
#ifndef __UAPI_DEF_IN6_ADDR_ALT
#define __UAPI_DEF_IN6_ADDR_ALT  0
#endif
#ifndef __UAPI_DEF_SOCKADDR_IN6
#define __UAPI_DEF_SOCKADDR_IN6  0
#endif
#ifndef __UAPI_DEF_IPV6_MREQ
#define __UAPI_DEF_IPV6_MREQ     0
#endif
#ifndef __UAPI_DEF_IPPROTO_V6
#define __UAPI_DEF_IPPROTO_V6    0
#endif
#ifndef __UAPI_DEF_IPV6_OPTIONS
#define __UAPI_DEF_IPV6_OPTIONS  0
#endif
#ifndef __UAPI_DEF_IN6_PKTINFO
#define __UAPI_DEF_IN6_PKTINFO   0
#endif

#include <stdint.h>
#include <sys/socket.h>

/* Byte-order helpers. Implemented in socket.c and also declared by
   <arpa/inet.h>; glibc's <netinet/in.h> declares them too, and network code
   routinely includes only this header and expects htons() to be there.
   Duplicate matching declarations across the two headers are fine in C. */
uint16_t htons(uint16_t hostshort);
uint16_t ntohs(uint16_t netshort);
uint32_t htonl(uint32_t hostlong);
uint32_t ntohl(uint32_t netlong);

typedef uint16_t in_port_t;
typedef uint32_t in_addr_t;

#ifndef __PXX_KERNEL_IN
struct in_addr {
  in_addr_t s_addr;
};

struct sockaddr_in {
  sa_family_t sin_family;
  in_port_t sin_port;
  struct in_addr sin_addr;
  unsigned char sin_zero[8];
};
#endif

#ifndef IPPROTO_IP
#define IPPROTO_IP 0
#endif
#ifndef IPPROTO_TCP
#define IPPROTO_TCP 6
#endif
#ifndef IPPROTO_UDP
#define IPPROTO_UDP 17
#endif

#define INADDR_ANY 0x00000000U

/* Ports below this need privilege to bind. */
#define IPPORT_RESERVED 1024
#define INADDR_LOOPBACK 0x7F000001U
#define INADDR_BROADCAST 0xFFFFFFFFU
#define INADDR_NONE 0xFFFFFFFFU

/* The classful address predicates. THESE TAKE A HOST-ORDER ADDRESS, which is
   why every caller wraps the argument in ntohl() -- busybox
   networking/libiproute/iptunnel.c:349, :353 and :357 all spell
   `IN_MULTICAST(ntohl(p->iph.daddr))'. Handing one a network-order address
   compiles, runs, and answers about the wrong byte.

   IN_MULTICAST is defined through IN_CLASSD rather than open-coded, because
   that is the relation that makes the constant checkable: class D is
   224.0.0.0/4, so the test is the top four bits being 1110. */
#define IN_CLASSA(a)       ((((uint32_t)(a)) & 0x80000000U) == 0)
#define IN_CLASSB(a)       ((((uint32_t)(a)) & 0xC0000000U) == 0x80000000U)
#define IN_CLASSC(a)       ((((uint32_t)(a)) & 0xE0000000U) == 0xC0000000U)
#define IN_CLASSD(a)       ((((uint32_t)(a)) & 0xF0000000U) == 0xE0000000U)
#define IN_MULTICAST(a)    IN_CLASSD(a)
#define IN_EXPERIMENTAL(a) ((((uint32_t)(a)) & 0xF0000000U) == 0xF0000000U)
#define IN_BADCLASS(a)     IN_EXPERIMENTAL(a)

/* The classful ADDRESS-PART constants, transcribed from this box's
   /usr/include/netinet/in.h (lines 175-208). The predicates above answer WHICH
   class an address is in; these split an address of a known class into its
   network and host halves, which is a different question and needs its own
   numbers. Found attempting busybox at 394 applets: networking/zcip.c:121 picks
   a link-local host part with `rand() & IN_CLASSB_HOST'.

   _HOST is written as the complement of _NET rather than as a literal, exactly
   as glibc writes it, because that is the relation a reader can check: a class
   B network mask is the top 16 bits, so the host part is the bottom 16. A
   literal 0x0000ffff would be equally correct and would not show its own
   derivation.

   WHY THIS MATTERED BEFORE IT WAS AN ERROR: until 2026-09-05 (`a157e88ee`) an
   undeclared identifier used as a value folded to 0 with a warning, so
   `rand() & IN_CLASSB_HOST' was `rand() & 0' -- zcip's address picker returned
   one constant address forever, and the loop below it could not iterate. It
   compiled, it linked, and it was in the 521-of-521 GREEN recorded on
   2026-09-04. */
#define IN_CLASSA_NET      0xff000000
#define IN_CLASSA_NSHIFT   24
#define IN_CLASSA_HOST     (0xffffffff & ~IN_CLASSA_NET)
#define IN_CLASSA_MAX      128
#define IN_CLASSB_NET      0xffff0000
#define IN_CLASSB_NSHIFT   16
#define IN_CLASSB_HOST     (0xffffffff & ~IN_CLASSB_NET)
#define IN_CLASSB_MAX      65536
#define IN_CLASSC_NET      0xffffff00
#define IN_CLASSC_NSHIFT   8
#define IN_CLASSC_HOST     (0xffffffff & ~IN_CLASSC_NET)
#define IN_LOOPBACKNET     127

#ifndef IPPROTO_ICMP
#define IPPROTO_ICMP   1
#endif
#ifndef IPPROTO_IGMP
#define IPPROTO_IGMP   2
#endif
#ifndef IPPROTO_IPIP
#define IPPROTO_IPIP   4
#endif
#ifndef IPPROTO_EGP
#define IPPROTO_EGP    8
#endif
#ifndef IPPROTO_PUP
#define IPPROTO_PUP   12
#endif
#ifndef IPPROTO_IDP
#define IPPROTO_IDP   22
#endif
#ifndef IPPROTO_TP
#define IPPROTO_TP    29
#endif
#ifndef IPPROTO_IPV6
#define IPPROTO_IPV6  41
#endif

/* IPPROTO_IPV6 socket options, the kernel's numbers (include/uapi/linux/in6.h) */
#define IPV6_ADDRFORM        1
#define IPV6_2292PKTINFO     2
#define IPV6_CHECKSUM        7
#define IPV6_NEXTHOP         9
#define IPV6_UNICAST_HOPS    16
#define IPV6_MULTICAST_IF    17
#define IPV6_MULTICAST_HOPS  18
#define IPV6_MULTICAST_LOOP  19
#define IPV6_ADD_MEMBERSHIP  20
#define IPV6_DROP_MEMBERSHIP 21
#define IPV6_JOIN_GROUP      IPV6_ADD_MEMBERSHIP
#define IPV6_LEAVE_GROUP     IPV6_DROP_MEMBERSHIP
#define IPV6_RECVERR         25   /* linux in6.h; libuv's udp.c */
#define IPV6_V6ONLY          26
#define IPV6_RECVPKTINFO     49
#define IPV6_PKTINFO         50
#define IPV6_RECVHOPLIMIT    51
#define IPV6_HOPLIMIT        52
#define IPV6_RECVTCLASS      66
#define IPV6_TCLASS          67
#define IPV6_2292HOPOPTS     3
#define IPV6_2292DSTOPTS     4
#define IPV6_2292RTHDR       5
#define IPV6_2292PKTOPTIONS  6
#define IPV6_2292HOPLIMIT    8
#define IPV6_AUTHHDR         10
#define IPV6_ROUTER_ALERT    22
#define IPV6_MTU_DISCOVER    23
#define IPV6_MTU             24
#define IPV6_JOIN_ANYCAST    27
#define IPV6_LEAVE_ANYCAST   28
#define IPV6_MULTICAST_ALL   29
#define IPV6_ROUTER_ALERT_ISOLATE 30
#define IPV6_RECVERR_RFC4884 31
#define IPV6_PMTUDISC_DONT   0
#define IPV6_PMTUDISC_WANT   1
#define IPV6_PMTUDISC_DO     2
#define IPV6_PMTUDISC_PROBE  3
#define IPV6_PMTUDISC_INTERFACE 4
#define IPV6_PMTUDISC_OMIT   5
#define IPV6_IPSEC_POLICY    34
#define IPV6_XFRM_POLICY     35
#define IPV6_HDRINCL         36
#define IPV6_RECVHOPOPTS     53
#define IPV6_HOPOPTS         54
#define IPV6_RTHDRDSTOPTS    55
#define IPV6_RECVRTHDR       56
#define IPV6_RTHDR           57
#define IPV6_RECVDSTOPTS     58
#define IPV6_DSTOPTS         59
#define IPV6_RECVPATHMTU     60
#define IPV6_PATHMTU         61
#define IPV6_DONTFRAG        62
#define IPV6_USE_MIN_MTU     63
#define IPV6_AUTOFLOWLABEL   70
#define IPV6_ADDR_PREFERENCES 72
#define IPV6_MINHOPCOUNT     73
#define IPV6_ORIGDSTADDR     74
#define IPV6_TRANSPARENT     75
#define IPV6_UNICAST_IF      76
#define IPV6_RECVFRAGSIZE    77
#define IPV6_FREEBIND        78
#ifndef IPPROTO_ROUTING
#define IPPROTO_ROUTING 43
#endif
#ifndef IPPROTO_FRAGMENT
#define IPPROTO_FRAGMENT 44
#endif
#ifndef IPPROTO_RSVP
#define IPPROTO_RSVP  46
#endif
#ifndef IPPROTO_GRE
#define IPPROTO_GRE   47
#endif
#ifndef IPPROTO_ESP
#define IPPROTO_ESP   50
#endif
#ifndef IPPROTO_AH
#define IPPROTO_AH    51
#endif
#ifndef IPPROTO_ICMPV6
#define IPPROTO_ICMPV6 58
#endif
#ifndef IPPROTO_NONE
#define IPPROTO_NONE  59
#endif
#ifndef IPPROTO_DSTOPTS
#define IPPROTO_DSTOPTS 60
#endif
#ifndef IPPROTO_SCTP
#define IPPROTO_SCTP 132
#endif
#ifndef IPPROTO_UDPLITE
#define IPPROTO_UDPLITE 136
#endif
#ifndef IPPROTO_RAW
#define IPPROTO_RAW  255
#endif

/* IPPROTO_IP level socket options -- setsockopt(fd, IPPROTO_IP, IP_x, ...).
   NONE OF THESE EXISTED HERE BEFORE 2026-09-04, and an absent one does not
   refuse: pxx warns and substitutes 0, and 0 is not a valid option number, so
   the call reaches the kernel as a request for something else. Measured over
   the 258-applet busybox build: networking/traceroute.c:1077 sets
   IP_MULTICAST_IF and got 0. The values are the kernel's, generated from
   include/uapi/linux/in.h rather than transcribed, and asserted row by row in
   test/c_crtl_header_constants.c. They are uniform across every Linux
   architecture -- this is protocol numbering, not an ABI. */
#define IP_TOS                      1
#define IP_TTL                      2
#define IP_HDRINCL                  3
#define IP_OPTIONS                  4
#define IP_ROUTER_ALERT             5
#define IP_RECVOPTS                 6
#define IP_RETOPTS                  7
#define IP_PKTINFO                  8
#define IP_RECVERR                  11
#define IP_PKTOPTIONS               9
#define IP_MTU_DISCOVER             10
#define IP_RECVERR                  11
#define IP_RECVTTL                  12
#define IP_RECVTOS                  13
#define IP_MTU                      14
#define IP_FREEBIND                 15
#define IP_IPSEC_POLICY             16
#define IP_XFRM_POLICY              17
#define IP_PASSSEC                  18
#define IP_TRANSPARENT              19
#define IP_ORIGDSTADDR              20
#define IP_MINTTL                   21
#define IP_NODEFRAG                 22
#define IP_CHECKSUM                 23
#define IP_BIND_ADDRESS_NO_PORT     24
#define IP_RECVFRAGSIZE             25
#define IP_RECVERR_RFC4884          26
#define IP_MULTICAST_IF             32
#define IP_MULTICAST_TTL            33
#define IP_MULTICAST_LOOP           34
#define IP_ADD_MEMBERSHIP           35
#define IP_DROP_MEMBERSHIP          36
#define IP_UNBLOCK_SOURCE           37
#define IP_BLOCK_SOURCE             38
#define IP_ADD_SOURCE_MEMBERSHIP    39
#define IP_DROP_SOURCE_MEMBERSHIP   40
#define IP_MSFILTER                 41
#define IP_MULTICAST_ALL            49
#define IP_UNICAST_IF               50
#define IP_LOCAL_PORT_RANGE         51
#define IP_PROTOCOL                 52

/* IP_MTU_DISCOVER argument values, and the multicast defaults. Kept apart from
   the option numbers above because they share the same 0..5 range and mixing
   them into one sorted list is how a reader picks the wrong constant. */
#define IP_PMTUDISC_DONT            0
#define IP_PMTUDISC_WANT            1
#define IP_PMTUDISC_DO              2
#define IP_PMTUDISC_PROBE           3
#define IP_PMTUDISC_INTERFACE       4
#define IP_PMTUDISC_OMIT            5
#define IP_DEFAULT_MULTICAST_LOOP   1
#define IP_DEFAULT_MULTICAST_TTL    1

/* IPv6 ADDRESSES ARE TYPES HERE, NOT A CLAIM THAT v6 SOCKETS WORK. The socket
   layer under <sys/socket.h> parses AF_INET only -- getsockname on a v6 peer
   answers 0.0.0.0. These exist because programs that never open a v6 socket
   still need the struct: busybox's networking/route.c passes a struct
   in6_rtmsg to an ioctl, and libbb sizes its address union by the larger of
   the two. Declaring the type is what lets those compile honestly; a v6
   connect() still fails, which is the truthful outcome and not a silent one. */
#ifndef __PXX_KERNEL_IN6
struct in6_addr {
  union {
    uint8_t  __u6_addr8[16];
    uint16_t __u6_addr16[8];
    uint32_t __u6_addr32[4];
  } __in6_u;
};
#define s6_addr   __in6_u.__u6_addr8
#define s6_addr16 __in6_u.__u6_addr16
#define s6_addr32 __in6_u.__u6_addr32
#endif

/* RFC 3493 address tests, byte-wise so they need no byte order. Each takes a
   `const struct in6_addr *`. libxcb's xcb_auth uses V4MAPPED. */
#define __PXX_IN6_B(a, i) (((const unsigned char *)(a))[i])
#define __PXX_IN6_Z(a, from, to) __pxx_in6_zero((const unsigned char *)(a), from, to)
static inline int __pxx_in6_zero(const unsigned char *b, int from, int to)
{
  int i;
  for (i = from; i < to; i++) if (b[i]) return 0;
  return 1;
}
#define IN6_IS_ADDR_UNSPECIFIED(a) __PXX_IN6_Z(a, 0, 16)
#define IN6_IS_ADDR_LOOPBACK(a) (__PXX_IN6_Z(a, 0, 15) && __PXX_IN6_B(a, 15) == 1)
#define IN6_IS_ADDR_V4MAPPED(a) \
  (__PXX_IN6_Z(a, 0, 10) && __PXX_IN6_B(a, 10) == 0xff && __PXX_IN6_B(a, 11) == 0xff)
#define IN6_IS_ADDR_V4COMPAT(a) \
  (__PXX_IN6_Z(a, 0, 12) && (__PXX_IN6_B(a, 15) > 1 || __PXX_IN6_B(a, 14) || __PXX_IN6_B(a, 13) || __PXX_IN6_B(a, 12)))
#define IN6_IS_ADDR_MULTICAST(a) (__PXX_IN6_B(a, 0) == 0xff)
#define IN6_IS_ADDR_LINKLOCAL(a) (__PXX_IN6_B(a, 0) == 0xfe && (__PXX_IN6_B(a, 1) & 0xc0) == 0x80)
#define IN6_IS_ADDR_SITELOCAL(a) (__PXX_IN6_B(a, 0) == 0xfe && (__PXX_IN6_B(a, 1) & 0xc0) == 0xc0)
/* a multicast address's scope, the low nibble of its second byte */
#define IN6_IS_ADDR_MC_NODELOCAL(a) (IN6_IS_ADDR_MULTICAST(a) && (__PXX_IN6_B(a, 1) & 0xf) == 0x1)
#define IN6_IS_ADDR_MC_LINKLOCAL(a) (IN6_IS_ADDR_MULTICAST(a) && (__PXX_IN6_B(a, 1) & 0xf) == 0x2)
#define IN6_IS_ADDR_MC_SITELOCAL(a) (IN6_IS_ADDR_MULTICAST(a) && (__PXX_IN6_B(a, 1) & 0xf) == 0x5)
#define IN6_IS_ADDR_MC_ORGLOCAL(a)  (IN6_IS_ADDR_MULTICAST(a) && (__PXX_IN6_B(a, 1) & 0xf) == 0x8)
#define IN6_IS_ADDR_MC_GLOBAL(a)    (IN6_IS_ADDR_MULTICAST(a) && (__PXX_IN6_B(a, 1) & 0xf) == 0xe)
static inline int __pxx_in6_eq(const unsigned char *x, const unsigned char *y)
{
  int i;
  for (i = 0; i < 16; i++) if (x[i] != y[i]) return 0;
  return 1;
}
#define IN6_ARE_ADDR_EQUAL(a, b) __pxx_in6_eq((const unsigned char *)(a), (const unsigned char *)(b))

#ifndef __PXX_KERNEL_IN6
struct sockaddr_in6 {
  sa_family_t sin6_family;
  in_port_t   sin6_port;
  uint32_t    sin6_flowinfo;
  struct in6_addr sin6_addr;
  uint32_t    sin6_scope_id;
};
#endif

/* IP_PKTINFO's ancillary payload, glibc's layout. busybox's udp_io sizes a
   cmsg buffer by it and writes ipi_spec_dst. */
#ifndef __PXX_KERNEL_IN
struct in_pktinfo {
  int            ipi_ifindex;   /* interface index */
  struct in_addr ipi_spec_dst;  /* local address */
  struct in_addr ipi_addr;      /* header destination address */
};
#endif

/* The v6 one, for completeness of the type (crtl has no IPV6_PKTINFO). */
#ifndef __PXX_KERNEL_IPV6
struct in6_pktinfo {
  struct in6_addr ipi6_addr;    /* src/dst IPv6 address */
  unsigned int    ipi6_ifindex; /* send/recv interface index */
};
#endif

extern const struct in6_addr in6addr_any;
extern const struct in6_addr in6addr_loopback;
#define IN6ADDR_ANY_INIT      { { { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 } } }
#define IN6ADDR_LOOPBACK_INIT { { { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1 } } }

#define INET_ADDRSTRLEN  16
#define INET6_ADDRSTRLEN 46

#ifndef __PXX_KERNEL_IN6
struct ipv6_mreq {
  struct in6_addr ipv6mr_multiaddr;
  unsigned int ipv6mr_interface;
};
#endif

#ifndef __PXX_KERNEL_IN
struct ip_mreq {
  struct in_addr imr_multiaddr;
  struct in_addr imr_interface;
};

/* source-specific multicast, glibc's layouts (libuv's unix/udp.c) */
struct ip_mreq_source {
  struct in_addr imr_multiaddr;
  struct in_addr imr_interface;
  struct in_addr imr_sourceaddr;
};

struct group_req {
  uint32_t gr_interface;
  struct sockaddr_storage gr_group;
};

struct group_source_req {
  uint32_t gsr_interface;
  struct sockaddr_storage gsr_group;
  struct sockaddr_storage gsr_source;
};
#endif

#ifndef MCAST_JOIN_GROUP
#define MCAST_JOIN_GROUP         42
#define MCAST_BLOCK_SOURCE       43
#define MCAST_UNBLOCK_SOURCE     44
#define MCAST_LEAVE_GROUP        45
#define MCAST_JOIN_SOURCE_GROUP  46
#define MCAST_LEAVE_SOURCE_GROUP 47
#endif

#endif
