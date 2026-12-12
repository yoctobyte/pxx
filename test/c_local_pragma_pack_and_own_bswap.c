/* Two cmake 3.31.9 C units:
   - libarchive's zipx_lzma_alone_init packs a LOCAL struct with
     `#pragma pack(push)` / `pack(1)` / `pack(pop)` inside the function body;
     the C parser took the marker only at file scope ("call to undeclared
     function: __PXX_PACK").
   - librhash's byte_order.h defines its own `static uint32_t bswap_32(...)`
     when no GCC >= 4.3 is announced. crtl's <endian.h> (reached through
     <stdlib.h> -> <sys/types.h>) included <byteswap.h> and so handed the
     program the macro bswap_32; glibc's <endian.h> uses only __bswap_32.
   bug-c-local-pragma-pack-and-endian-exports-bswap */
#include <stdlib.h>
#include <endian.h>
#include <stdint.h>
#include <stdio.h>
#include <stddef.h>

static uint32_t bswap_32(uint32_t x)
{
  x = ((x << 8) & 0xFF00FF00u) | ((x >> 8) & 0x00FF00FFu);
  return (x >> 16) | (x << 16);
}

int main(void)
{
#pragma pack(push)
#pragma pack(1)
  struct hdr {
    uint8_t bytes[5];
    uint64_t size;
  } h;
#pragma pack(pop)
  struct after { char c; int i; };
  h.size = 7;
  printf("%zu %zu %zu %u\n", sizeof h, offsetof(struct hdr, size),
         sizeof(struct after), (unsigned)h.size);
  printf("%08x %08x\n", bswap_32(0x11223344u), htobe32(0x11223344u));
  return 0;
}
