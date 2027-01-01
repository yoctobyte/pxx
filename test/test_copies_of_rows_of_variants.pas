program test_copies_of_rows_of_variants; {$mode objfpc}{$H+}
uses variants;
type T1 = array[1..2] of Variant; T2 = array[0..1] of T1; P2 = ^T2; HR = record x: Byte; y: T2; end; D2 = array of T1;
var q: string; n: Integer;
procedure junk; var a: array[0..9] of string; i: Integer; begin for i := 0 to 9 do a[i] := 'zz' + chr(65 + i); end;
procedure sh(const x: T1); begin junk; write(string(x[1]), string(x[2]), ' '); end;
function mk: T1; begin inc(n); mk[1] := q + chr(65 + n); mk[2] := q + chr(97 + n); end;
function id(x: T1): T1; begin id := x; end;
procedure sw(var x, y: T1); var t: T1; begin t := x; x := y; y := t; end;
procedure c0; var a: T2; begin a[1] := mk; sh(a[1]); end;
procedure c1; var a: T1; begin a := id(mk); sh(a); end;
procedure c2; var a: T2; begin a[1] := id(mk); sh(a[1]); end;
procedure c3; var a, b: T2; begin a[1] := mk; b[0] := mk; sw(a[1], b[0]); sh(a[1]); sh(b[0]); end;
procedure c4; var a, b: T2; begin a[1] := mk; b[1] := a[1]; a[1] := mk; sh(a[1]); sh(b[1]); end;
procedure c5; var h: HR; b: T2; begin h.y[1] := mk; b[1] := h.y[1]; h.y[1] := mk; sh(h.y[1]); sh(b[1]); end;
procedure c6; var h: HR; p: P2; begin h.y[1] := mk; new(p); p^[1] := h.y[1]; p^[0] := p^[1]; h.y[1] := mk; sh(h.y[1]); sh(p^[1]); sh(p^[0]); dispose(p); end;
procedure c7; var h: HR; b: T2; begin h.y[1] := mk; b[1] := id(h.y[1]); h.y[1] := mk; sh(h.y[1]); sh(b[1]); end;
procedure c8; var b, c: D2; begin setlength(b, 2); b[1] := mk; c := copy(b); c[0] := id(b[1]); b[1] := id(mk); sh(b[1]); sh(c[1]); sh(c[0]); end;
procedure c9; var p: P2; begin new(p); p^[1] := mk; p^[0] := id(p^[1]); p^[1] := id(mk); sh(p^[1]); sh(p^[0]); dispose(p); end;
procedure ca; var b: D2; a: T2; begin setlength(b, 2); b[1] := mk; a[1] := b[1]; b[0] := a[1]; b[1] := mk; sh(a[1]); sh(b[0]); sh(b[1]); end;
procedure all; begin c0; c1; c2; c3; c4; c5; c6; c7; c8; c9; ca; end;
var h: PtrUInt; i: Integer;
begin q := 'q'; q := q + 'r'; c0; writeln; c1; writeln; c2; writeln; c3; writeln; c4; writeln; c5; writeln; c6; writeln; c7; writeln; c8; writeln; c9; writeln; ca; writeln; begin all; h := getheapstatus.totalallocated; for i := 1 to 9 do all; write(getheapstatus.totalallocated - h); end; writeln; writeln; end.
