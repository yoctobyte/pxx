#pragma once
/* test/c_crtl_impl_includes_its_own_headers.c: an override that replaces
   libc's netinet/in.h, as systemd's does (no INADDR_LOOPBACK). */
#include <stdint.h>
#include <sys/socket.h>
typedef uint32_t in_addr_t;
typedef uint16_t in_port_t;
struct in_addr { in_addr_t s_addr; };
struct sockaddr_in { sa_family_t sin_family; in_port_t sin_port; struct in_addr sin_addr; unsigned char sin_zero[8]; };
#define IPPROTO_TCP 6
