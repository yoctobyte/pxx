/* SPDX-License-Identifier: Zlib */
/* `((part)[a])[i]->field` on a 2-D array of struct POINTERS: the decayed row
   lost the pointed-at record, so every field (bit-field or not) read offset
   0. pxx's C++ emitter writes every 2-D access this way; gcc's
   ix86_split_long_move tests REG_P (part[0][0]) on `rtx part[2][4]`, and cc1
   split a 16-byte load in the order that clobbers its address register.
   Exit code 42 when every read matches gcc. */
struct r { unsigned code : 16; unsigned mode : 8; long pad; };
static struct r A = { 0x12, 0x2a, 5 }, B = { 0x13, 0x30, 7 };
struct r *part[2][4];

int main (void)
{
  struct r *lp[2][4];
  int s = 0;
  part[0][0] = &A; part[1][0] = &B; part[1][3] = &A;
  lp[0][0] = &A; lp[1][0] = &B;
  if (((part)[0])[0]->code == 0x12) s |= 1;
  if (((part)[1])[0]->code == 0x13) s |= 2;
  if (((part)[1])[3]->pad == 5) s |= 4;
  if (((lp)[0])[0]->code == 0x12) s |= 8;
  if (((lp)[1])[0]->mode == 0x30) s |= 16;
  if ((((lp)[1])[0])->pad == 7) s |= 32;
  ((lp)[1])[0]->pad = 9;
  if (B.pad == 9) s |= 64;
  return s == 127 ? 42 : s;
}
