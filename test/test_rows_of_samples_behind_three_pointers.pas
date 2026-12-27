{ as the JPEG library in Pascal has them }
{$mode objfpc}{$H+}
type JP = ^JS; JS = Byte; RP = ^ROW; T0 = 0..(MaxInt div SizeOf(JS)) - 1; SA = array[T0] of JS; ROW = ^SA;
 T1 = 0..(MaxInt div SizeOf(ROW)) - 1; RA = array[T1] of ROW; ARR = ^RA; T2 = 0..(MaxInt div SizeOf(ARR)) - 1; IA = array[T2] of ARR; IMG = ^IA;
var bufs: array[0..2, 0..1, 0..3] of Byte; rows: array[0..2, 0..1] of ROW; pl: array[0..2] of ARR; i, j: Integer;
procedure Conv(ib: ARR; ob: IMG; n: LongWord; cnt: Integer);
var ip, o0, o1, o2: ROW; c: LongWord;
begin while cnt > 0 do begin Dec(cnt); ip := ib^[0]; Inc(RP(ib)); o0 := ob^[0]^[n]; o1 := ob^[1]^[n]; o2 := ob^[2]^[n]; Inc(n);
 for c := 0 to 3 do begin o0^[c] := JS((ip^[0] + 1) shr 0); o1^[c] := JS(ip^[0] + 10); o2^[c] := ip^[0] + 20; Inc(JP(ip)); end; end; end;
procedure Fill(a: ARR; w: Integer; r1, r2: Integer; cnt: Integer; nc: LongWord);
var s, d: ROW; begin a^[r2] := a^[r1]; Inc(RP(a), 1); WriteLn(PtrUInt(a^[0]) = PtrUInt(rows[0, 1])); end;
begin for i := 0 to 2 do begin for j := 0 to 1 do rows[i, j] := @bufs[i, j]; pl[i] := @rows[i]; end;
 for i := 0 to 3 do begin bufs[0, 0, i] := i; bufs[0, 1, i] := 100 + i; end; Conv(pl[0], @pl, 0, 2);
 for i := 0 to 2 do for j := 0 to 1 do Write(bufs[i, j, 0], ' ', bufs[i, j, 3], ' '); WriteLn; Fill(pl[0], 4, 1, 1, 1, 4); end.
