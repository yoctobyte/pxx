program test_packed_record_fields_at_odd_addresses;
{ A packed record at an odd address: the next element of an array of them, and
  one inside another. xtensa faults on a word there.
  bug-a-a-packed-record-at-an-odd-address-faults-on-xtensa }
type
  TA = packed record i: LongInt; c: Byte; end;
  TO_ = packed record c: Byte; a: TA; end;
  TReg = packed record a, b: LongInt; c: array[0..1] of LongInt; end;
  TNest = packed record t: Byte; r: TReg; e: Byte; end;
  TMix = packed record b: Byte; w: Word; arr: array[0..2] of LongInt; d: Double; q: Int64; e: Single; end;
var
  a: array[0..2] of TA; o: TO_; k, t: LongInt; p: ^TA;
  g: TReg; n: array[0..1] of TNest; m: array[0..1] of TMix;
begin
  t := 0;
  for k := 0 to 2 do begin a[k].i := k * 70000; a[k].c := k; end;
  for k := 0 to 2 do t := t * 3 + a[k].i + a[k].c;
  WriteLn(t);
  o.a.i := 80000; o.a.c := 3; p := @o.a; p^.i := p^.i + 1; WriteLn(o.a.i + o.a.c);
  g.a := 1; g.b := g.a + 2; g.c[1] := g.b * 2; WriteLn(g.a, g.b, g.c[1]);
  n[1].r := g; n[1].r.c[1] := n[1].r.c[1] + n[1].r.a; Inc(n[1].r.b); WriteLn(n[1].r.b, n[1].r.c[1]);
  for k := 0 to 1 do
    with m[k] do begin w := 60000 + k; arr[k + 1] := 70000; Inc(arr[k + 1], k); d := k + 0.25; q := Int64(k + 1) shl 40; e := d * 2; Inc(q); end;
  m[0].arr[2] := m[1].arr[2];
  for k := 0 to 1 do WriteLn(m[k].w, ' ', m[k].arr[2], ' ', m[k].d:0:2, ' ', m[k].q, ' ', m[k].e:0:1);
end.
