program test_insert_of_variant_elements; {$mode objfpc}{$H+}
uses variants;
type VA = array of Variant;
var q: string;
procedure show(const v: VA); var i: Integer; begin for i := 0 to high(v) do write(string(v[i]), ' '); end;
procedure c0; var a: VA; v: Variant; begin v := q + 'a'; a := [1, 2]; insert(v, a, 1); v := q + 'z'; show(a); insert(v, a, 0); v := 5; show(a); end;
procedure c1; var a: VA; begin insert(5, a, 0); insert(q + 'b', a, 0); insert(2.5, a, 1); insert(True, a, 9); show(a); end;
procedure c2; var a, b: VA; i: Integer; begin b := [q + 'c']; for i := 1 to 5 do insert(b[0], a, i div 2); b := nil; show(a); delete(a, 1, 2); show(a); end;
procedure c3; var a: array of VA; begin setlength(a, 2, 2); a[0][1] := q + 'd'; insert(a[0][1], a[1], 0); a[0] := nil; show(a[1]); insert(a[1], a[1], 1); show(a[1]); end;
procedure c4; var a: array of string; v: Variant; begin v := q + 'e'; insert(v, a, 0); insert('x', a, 0); write(a[0], a[1]); end;
procedure all; begin c0; c1; c2; c3; c4; end;
var h: PtrUInt; i: Integer;
begin q := 'q'; q := q + 'q'; c0; writeln; c1; writeln; c2; writeln; c3; writeln; c4; writeln; begin all; h := getheapstatus.totalallocated; for i := 1 to 9 do all; write(getheapstatus.totalallocated - h); end; writeln; writeln; end.
