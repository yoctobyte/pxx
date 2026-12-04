/* crtl's <linux/netlink.h> sets the kernel's guard, __LINUX_NETLINK_H, so a
   program's own copy of the base protocol behind that guard (libnl-tiny's
   <netlink/netlink-kernel.h>) is skipped, as it is with the kernel's header.
   Before, both bodies were read: "redefinition of 'struct sockaddr_nl'". */
#include <stdio.h>
#include <sys/socket.h>
#include <linux/netlink.h>

#ifndef __LINUX_NETLINK_H
#define __LINUX_NETLINK_H
struct sockaddr_nl { int not_the_kernels; };
#endif

int main(void)
{
    struct sockaddr_nl a;
    a.nl_family = AF_NETLINK;
    printf("%d %d %d\n", (int)sizeof a, (int)a.nl_family, (int)NLMSG_HDRLEN);
    return 0;
}
