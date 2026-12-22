/* -fvisibility=hidden: a definition without a visibility attribute is HIDDEN,
   an explicit visibility("default") (systemd's _public_) still exports,
   as gcc writes them. The row compiles this with and without the flag and
   compares readelf with gcc's. crtl's copies keep their own binding.
   feature-c-emit-obj-objects-can-go-into-a-shared-library */
#define _public_ __attribute__((__visibility__("default")))
int plain(void) { return 1; }
_public_ int pub(void) { return 2; }
__attribute__((visibility("hidden"))) int hid(void) { return 3; }
int gdata = 4;
_public_ int pdata = 5;
static int st(void) { return 6; }
int useall(void) { return plain()+pub()+hid()+gdata+pdata+st(); }
