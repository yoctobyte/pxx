{ SwapEndian, BEtoN, NtoBE, LEtoN and NtoLE have no one-byte overload. fpc
  3.2.2 widens a Byte argument to Word and a ShortInt to SmallInt, so the
  result is two bytes wide and the swap moves the byte into the high half.
  FPC machoutils.pas:713 calls NtoLe on Byte fields.
  feature-p-byte-order-routines-widen-a-one-byte-argument }
program byte_order_routines_widen_a_one_byte_argument;
type
  TList = record n_type, n_sect: byte; n_desc: shortint; end;
var
  b: byte; s: shortint; r: byte; w: word; i: smallint; l: TList;
begin
  b := 200; s := -3;
  r := NtoLE(b); writeln(r);
  writeln(SizeOf(NtoLE(b)), ' ', SizeOf(NtoLE(s)), ' ', SizeOf(BEtoN(b)), ' ',
          SizeOf(SwapEndian(b)), ' ', SizeOf(LEtoN(b)), ' ', SizeOf(NtoBE(s)));
  writeln(NtoLE(s), ' ', NtoBE(b), ' ', SwapEndian(b), ' ', LEtoN(s), ' ', BEtoN(b));
  w := NtoBE(b); writeln(w);
  i := SwapEndian(s); writeln(i);
  i := NtoBE(s); writeln(i);
  writeln(SwapEndian(byte(1)), ' ', SwapEndian(shortint(-1)), ' ', NtoLE(byte(255)) + 1);
  l.n_type := 14; l.n_sect := 1; l.n_desc := -8;
  l.n_type := NtoLE(l.n_type); l.n_sect := LEtoN(l.n_sect); l.n_desc := NtoLE(l.n_desc);
  writeln(l.n_type, ' ', l.n_sect, ' ', l.n_desc);
end.
