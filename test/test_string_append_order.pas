{$mode objfpc}{$H+}
program test_string_append_order;
type R = record s: string; end;
var s: string; r1: R; a: array[0..1] of string; n: Integer; ps: ^string;
function f(const t: string): string; begin s := s + '<' + t + '>'; r1.s := r1.s + '['; a[0] := a[0] + '{'; f := t; end;
function ix: Integer; begin Inc(n); ix := 0; end;
procedure V(var x: string); begin x := x + f('v'); x := x + f('v') + 'k'; x := x + x; x := x + 'a' + x + x; end;
procedure W(var x: string; const y: string); begin x := x + y; x := x + y + y; end;
begin
s := 'S'; s := s + f('a'); WriteLn(s);
s := 'S'; s := s + f('a') + 'b'; WriteLn(s);
s := 'S'; s := s + 'b' + f('a'); WriteLn(s);
s := 'S'; s := s + f('a') + f('b'); WriteLn(s);
r1.s := 'R'; r1.s := r1.s + f('a'); WriteLn(r1.s);
r1.s := 'R'; r1.s := r1.s + 'x' + f('a'); WriteLn(r1.s);
a[0] := 'A'; a[0] := a[0] + f('a'); WriteLn(a[0]);
a[ix] := a[ix] + f('q') + '!'; WriteLn(a[0], n);
s := 'S'; V(s); WriteLn(s);
s := 'S'; s := s + s + 'x' + s; WriteLn(s);
s := 'pq'; ps := @s; ps^ := ps^ + s + ps^ + '.'; WriteLn(s);
s := 'pq'; s := s + s[1] + s[2] + Copy(s, 1, 1); WriteLn(s);
s := 'pq'; W(s, 'mn'); WriteLn(s); s := 'pq'; W(s, s + 'z'); WriteLn(s);
s := ''; s := s + #13 + #10; WriteLn(Length(s)); s := s + 'a' + 'b'; WriteLn(Length(s));
end.
