{ Reads, stores, += and with; constants, class fields, arrays, results. }
program bq;
{$mode objfpc}{$H+}{$COPERATORS ON}
uses SysUtils;
type TC = (red, green, blue); TBit = bitpacked record on1, off1: Boolean; lvl: 0..15; col: TC; sgn: -8..7; end; PBit = ^TBit;
 TN = record n: Integer; b: TBit; t: Byte; end; TCl = class F: TBit; G: bitpacked record x: 0..3; y: 0..63; end; procedure Go; end;
 TO3 = bitpacked record a: 0..127; m: 0..1023; z: 0..127; end;
const C1: TBit = (on1: True; off1: False; lvl: 9; col: blue; sgn: 5);
 CA: array[0..1] of TBit = ((on1: False; off1: True; lvl: 1; col: green; sgn: 7), (on1: True; off1: True; lvl: 15; col: red; sgn: 6));
procedure TCl.Go; begin F.lvl := 3; F.sgn := -1; G.y := 63; G.x := 1; end;
function Mk(l: Integer): TBit; begin Result := C1; Result.lvl := l; end;
procedure Show(const b: TBit); begin WriteLn(b.on1, b.off1, b.lvl, b.col, b.sgn); end;
procedure ByV(b: TBit); begin b.lvl := 0; Show(b); end;
function Side(var b: TBit): Integer; begin b.off1 := True; Result := 6; end;
var b, b2: TBit; p: PBit; n: TN; c: TCl; i: Integer; a: array of TBit; o: array[0..2] of TO3; s: set of TC;
begin
 Show(C1); Show(CA[0]); Show(CA[1]); b := C1; ByV(b); Show(b); b := Mk(4); Show(b); Show(Mk(2)); WriteLn(Mk(7).lvl);
 b.off1 := False; b.lvl := Side(b); Show(b); p := @b; p^.col := red; p^.on1 := not p^.on1; Show(p^);
 with n.b do begin on1 := True; lvl := 12; col := green; sgn := -2; off1 := lvl > 5; end; n.t := 77; n.n := -1; Show(n.b); WriteLn(n.n, n.t, SizeOf(TN), SizeOf(TBit));
 c := TCl.Create; c.Go; Show(c.F); WriteLn(c.G.x, c.G.y, SizeOf(c.G)); c.Free;
 SetLength(a, 4); for i := 0 to 3 do begin a[i].lvl := i * 3; a[i].sgn := i - 2; a[i].col := TC(i mod 3); end; for i := 0 to 3 do Show(a[i]);
 for i := 0 to 2 do begin o[i].a := 100 + i; o[i].m := 1000 + i; o[i].z := 50 + i; end; for i := 0 to 2 do Write(o[i].a, ' ', o[i].m, ' ', o[i].z, ' '); WriteLn(SizeOf(o));
 b.lvl += 3; b.lvl -= 1; b.sgn *= 2; b.sgn := b.sgn div 2; Show(b); b.lvl := b.lvl * 2 + 1; b.sgn := -b.sgn; Show(b); if b.col in [red, blue] then WriteLn('in'); s := [b.col]; WriteLn(blue in s); case b.lvl of 13: WriteLn('13'); else WriteLn('?'); end;
 WriteLn(IntToStr(b.lvl), Format('%d %d', [b.lvl, b.sgn]), Ord(b.on1), Ord(b.col), b.sgn < 0, b.lvl shl 2, -b.lvl);
 b2 := b; Show(b2); b2 := Default(TBit); Show(b2);
end.
