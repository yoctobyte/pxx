/* A call through an __attribute__((ms_abi)) function pointer uses the
   Microsoft x64 convention: rcx, rdx, r8, r9, 32 bytes of shadow space, the
   fifth argument on at [rsp+32]. GRUB declares every EFI protocol member that
   way; pxx called them in SysV and the firmware took a #GP. The callees are
   gcc's (c_ms_abi_function_pointer_call_main.c), so the convention is checked
   against the compiler that defines it. */
typedef unsigned long long u64;
struct services {
  u64 (__attribute__((ms_abi)) *three)(u64 a, u64 b, u64 c);
  u64 (__attribute__((ms_abi)) *eight)(u64 a, u64 b, u64 c, u64 d,
                                        u64 e, u64 f, u64 g, u64 h);
  u64 (__attribute__((ms_abi)) *deref)(u64 *p, u64 add);
};
u64 use_services(struct services *s)
{
  u64 v = 40;
  u64 r = s->three(1, 2, 3);
  r = r * 100000000ull + s->eight(1, 2, 3, 4, 5, 6, 7, 8);
  return r + s->deref(&v, 2);
}
