# bug: crtl <linux/types.h> has no __bitwise

`typedef int __bitwise snd_pcm_state_t;` (<sound/asound.h>, from the host)
named the typedef `__bitwise`; a member of type snd_pcm_state_t was then an
unknown type name. Reported by Nodisx: usbhid's drivers/lib/alsa.c and
usbhid/uac.c (Rainyday 9a00279). Linux defines `__bitwise` empty unless
__CHECKER__, and `__bitwise__` as `__bitwise`; crtl now does the same.

Test: test/c_linux_types_bitwise_is_empty.c (rc 42, gcc too).
