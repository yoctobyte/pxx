program test_class_members_through_a_class_reference;
{$mode objfpc}{$H+}
type TR = record n: Integer; end; TA = class public class var V: Integer; S: string; R: TR; A: array[0..2] of Integer; private class var FP: string; class function GI(i: Integer): Integer; static; class procedure SI(i, z: Integer); static; public class property P: string read FP write FP; class property I[x: Integer]: Integer read GI write SI; const K = 7; var inst: Integer; end; TAC = class of TA; TB = class(TA) end; TH = record c: TAC; a: array[1..2] of TAC; end;
class function TA.GI(i: Integer): Integer; begin Result := A[i]; end; class procedure TA.SI(i, z: Integer); begin A[i] := z; end;
var c: TAC; h: TH; i: Integer; 
begin
  c := TB; h.c := TA; i := 2; h.a[i] := TB; c.V := 4; c.S := 'ab'; c.S := c.S + 'c'; c.R.n := 9; c.A[1] := 5; c.P := 'pp'; c.I[2] := 6; Inc(c.V); writeln(TA.V, c.S, c.S[2], Length(c.S), h.c.R.n, h.a[i].A[1], h.a[2].P, h.c.I[2], h.c.I[1]); c.V := c.V + 1;
  if c.V = 6 then writeln('six'); for i := 1 to c.V - 3 do write(i); writeln(c.ClassName);
end.
