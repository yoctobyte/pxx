{ The bytes: ordinals bit by bit, the rest and variant branches on a byte, no padding. }
{$mode objfpc}
type E3 = (g0, g1, g2); E2 = (f0, f1); EB = (b0, b9 = 9); EN = (m1 = -3, n2 = 2);
 R1 = bitpacked record a: 0..3; b: 0..7; c: Boolean; end;
 R2 = bitpacked record a: 0..3; s: -4..3; e: E3; f: E2; g: EB; ch: Char; h: EN; end;
 R3 = bitpacked record a: 0..3; b: Byte; c: Word; d: Integer; e: 0..1; end;
 R4 = bitpacked record a: 0..7; r: R1; b: 0..7; w: array[0..1] of Byte; c: 0..7; end;
 R5 = bitpacked record a: 0..7; case Boolean of True: (x: 0..31; y: 0..31); False: (z: Word); end;
 R6 = bitpacked record a: 0..7; case b: Boolean of True: (x: 0..31); False: (z: 0..511); end;
 R7 = bitpacked record x: 0..100; p: Double; y: 0..1000000; end;
 R8 = record q: Byte; r: R7; t: R1; u: Byte; end;

 RA = bitpacked record a: 0..127; b: 0..1023; c: 0..127; end;
procedure D(const n: string; const r; s: Integer); var i: Integer; begin Write(n, ' ', s, ':'); for i := 0 to s - 1 do Write(' ', PByte(@r)[i]); WriteLn; end;
var v1: R1; v2: R2; v3: R3; v4: R4; v5: R5; v6: R6; v7: R7; v8: R8; va: RA; i: Integer; aa: array[0..2] of RA;
begin
 FillChar(v1, SizeOf(v1), 0); FillChar(v2, SizeOf(v2), 0); FillChar(v3, SizeOf(v3), 0); FillChar(v4, SizeOf(v4), 0); FillChar(v5, SizeOf(v5), 0); FillChar(v6, SizeOf(v6), 0); FillChar(v7, SizeOf(v7), 0); FillChar(va, SizeOf(va), 0); FillChar(aa, SizeOf(aa), 0);
 v1.a := 2; v1.b := 5; v1.c := True; D('r1', v1, SizeOf(v1)); WriteLn(v1.a, v1.b, v1.c);
 v2.a := 1; v2.s := -3; v2.e := g2; v2.f := f1; v2.g := b9; v2.ch := 'x'; v2.h := m1; D('r2', v2, SizeOf(v2)); WriteLn(v2.a, ' ', v2.s, ' ', Ord(v2.e), ' ', Ord(v2.f), ' ', Ord(v2.g), ' ', v2.ch, ' ', Ord(v2.h));
 v3.a := 3; v3.b := 200; v3.c := 50000; v3.d := -7; v3.e := 1; D('r3', v3, SizeOf(v3)); WriteLn(v3.a, ' ', v3.b, ' ', v3.c, ' ', v3.d, ' ', v3.e);
 v4.a := 5; v4.r := v1; v4.b := 6; v4.w[1] := 9; v4.c := 7; D('r4', v4, SizeOf(v4)); WriteLn(v4.r.b, v4.b, v4.c);
 v5.a := 7; v5.x := 21; v5.y := 30; D('r5', v5, SizeOf(v5)); v5.z := 1; D('r5', v5, SizeOf(v5));
 v6.a := 7; v6.b := True; v6.z := 300; D('r6', v6, SizeOf(v6)); v6.x := 1; D('r6', v6, SizeOf(v6));
 v7.x := 99; v7.p := 5; v7.y := 999999; D('r7', v7, SizeOf(v7)); WriteLn(v7.x, ' ', v7.y);
 WriteLn(SizeOf(R8), ' ', PtrUInt(@v8.r) - PtrUInt(@v8), ' ', PtrUInt(@v8.t) - PtrUInt(@v8), ' ', PtrUInt(@v8.u) - PtrUInt(@v8), ' ', BitSizeOf(v1.b), ' ', BitSizeOf(v1));
 va.a := 100; va.b := 1000; va.c := 77; D('ra', va, SizeOf(va)); for i := 0 to 2 do begin aa[i].b := 600 + i; aa[i].c := i + 1; end; D('aa', aa, SizeOf(aa));
 with va do begin b := b + 5; a := a + 1; c := c - 7; end; WriteLn(va.a, ' ', va.b, ' ', va.c);
end.
