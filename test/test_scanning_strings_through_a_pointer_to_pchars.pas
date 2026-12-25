{ Also PByte and Double. }
{$mode objfpc}{$H+}
type PPC = ^PChar; PPB = ^PByte; PD = ^Double; PPD = ^PD; TA = array of PChar;
function Len(p: PPC; n: Integer): Integer; var k: Integer; begin Result := 0; k := 0; while p[n][k] <> #0 do begin Inc(k); Inc(Result); end; end;
var a: TA; q: PPC; b: array[0..2] of Byte = (1, 2, 200); pb: array[0..1] of PByte; ppb1: PPB; d: Double; pd1: PD; ppd1: PPD; s: string;
begin
  SetLength(a, 2); a[0] := 'hello'; a[1] := 'you'; q := @a[0];
  WriteLn(Len(q, 0), ' ', Len(q, 1));
  s := q[0][1] + q[1][2]; WriteLn(s); WriteLn(UpCase(q[1][0]), Ord(q[1][1]));
  case q[0][0] of 'h': WriteLn('h!'); else WriteLn('?'); end;
  pb[0] := @b[0]; pb[1] := @b[1]; ppb1 := @pb[0]; WriteLn(ppb1[0][2], ' ', ppb1[1][0]); ppb1[1][0] := 7; WriteLn(b[1], ' ', b[2]);
  d := 2.5; pd1 := @d; ppd1 := @pd1; WriteLn(ppd1[0][0]:0:2); ppd1[0][0] := 3.25; WriteLn(d:0:2);
end.
