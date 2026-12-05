/* socketpair, sendmsg/recvmsg with SCM_RIGHTS, AF_UNIX bind/connect and
   send/recv flags, on every hosted target. crtl used the real calls only
   where long is 64 bits: on i386 and arm32 socketpair answered ENOSYS and an
   AF_UNIX address was refused before any system call.
   bug-crtl-socketpair-and-real-sendmsg-are-64-bit-only */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <stddef.h>

int main(void)
{
  int sv[2], pp[2], r, fd;
  char buf[32];
  struct msghdr m;
  struct iovec io;
  union { struct cmsghdr h; char b[CMSG_SPACE(sizeof(int))]; } u;
  struct cmsghdr *c;

  /* the kernel's layout on LP64 and ILP32 alike: msghdr 56/28, cmsghdr 16/12 */
  printf("layout %s\n", sizeof(struct msghdr) == 7 * sizeof(long) &&
         sizeof(struct cmsghdr) == sizeof(size_t) + 8 ? "kernel" : "WRONG");
  r = socketpair(AF_UNIX, SOCK_STREAM, 0, sv);
  printf("socketpair %d\n", r);
  if (r != 0) return 1;

  /* send flags reach the kernel: MSG_DONTWAIT on an empty socket */
  r = (int)recv(sv[1], buf, sizeof buf, MSG_DONTWAIT);
  printf("recv empty %d %s\n", r, errno == EAGAIN ? "EAGAIN" : "other");
  send(sv[0], "hello", 5, 0);
  r = (int)recv(sv[1], buf, 2, MSG_PEEK);
  printf("peek %d %.2s\n", r, buf);
  r = (int)recv(sv[1], buf, sizeof buf, 0);
  printf("recv %d %.5s\n", r, buf);

  /* a descriptor through SCM_RIGHTS: a pipe's read end */
  if (pipe(pp) != 0) return 1;
  memset(&m, 0, sizeof m);
  memset(&u, 0, sizeof u);
  io.iov_base = "x"; io.iov_len = 1;
  m.msg_iov = &io; m.msg_iovlen = 1;
  m.msg_control = u.b; m.msg_controllen = sizeof u.b;
  c = CMSG_FIRSTHDR(&m);
  c->cmsg_level = SOL_SOCKET; c->cmsg_type = SCM_RIGHTS; c->cmsg_len = CMSG_LEN(sizeof(int));
  memcpy(CMSG_DATA(c), &pp[0], sizeof(int));
  printf("sendmsg %d\n", (int)sendmsg(sv[0], &m, 0));
  memset(&m, 0, sizeof m);
  memset(&u, 0, sizeof u);
  io.iov_base = buf; io.iov_len = sizeof buf;
  m.msg_iov = &io; m.msg_iovlen = 1;
  m.msg_control = u.b; m.msg_controllen = sizeof u.b;
  printf("recvmsg %d\n", (int)recvmsg(sv[1], &m, 0));
  c = CMSG_FIRSTHDR(&m);
  fd = -1;
  if (c && c->cmsg_type == SCM_RIGHTS) memcpy(&fd, CMSG_DATA(c), sizeof(int));
  write(pp[1], "via", 3);
  r = fd >= 0 ? (int)read(fd, buf, 3) : -1;
  printf("passed fd reads %d %.3s\n", r, r == 3 ? buf : "");

  /* AF_UNIX datagram, abstract address */
  {
    struct sockaddr_un a;
    socklen_t al;
    int s1 = socket(AF_UNIX, SOCK_DGRAM, 0), s2 = socket(AF_UNIX, SOCK_DGRAM, 0);
    memset(&a, 0, sizeof a);
    a.sun_family = AF_UNIX;
    /* per process: two runs at once (a test diffing against gcc) must not
       share the name, or the loser's recv blocks */
    r = snprintf(a.sun_path + 1, sizeof a.sun_path - 1, "pxxsock%d", (int)getpid());
    al = (socklen_t)(offsetof(struct sockaddr_un, sun_path) + 1 + r);
    printf("bind %d\n", bind(s1, (struct sockaddr *)&a, al));
    printf("sendto %d\n", (int)sendto(s2, "dg", 2, 0, (struct sockaddr *)&a, al));
    r = (int)recv(s1, buf, sizeof buf, 0);
    printf("dgram %d %.2s\n", r, buf);
  }
  return 0;
}
