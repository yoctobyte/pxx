/* Built with -Itest/fixtures/crtl_override_inc, whose netinet/in.h replaces
   libc's. crtl's resolv.c, pulled into this compile, still includes crtl's
   own <netinet/in.h> (INADDR_LOOPBACK), and keeps its own struct tags.
   bug-c-crtl-sources-share-their-header-tags-with-the-program; gcc is the
   oracle. */
#include <stdio.h>
#include <netinet/in.h>
#include <netdb.h>
int main(void) { struct hostent *h = gethostbyname("localhost"); printf("%d\n", h != 0); return 0; }
