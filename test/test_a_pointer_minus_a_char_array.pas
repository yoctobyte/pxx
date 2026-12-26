{ The difference is a number, for variables, fields and rows. }
{$mode objfpc}{$H+}
uses SysUtils;
type TR = record b: array[0..7] of Char; end; PCh = ^Char;
var r: TR; pr: ^TR; bf: array[0..63] of Char; one: array[1..5] of Char; p: PChar; q: PCh; n: PtrInt; rows: array[0..1, 0..7] of Char;
procedure Loc; var lb: array[0..9] of Char; e: PChar; begin lb := 'local'; e := StrScan(lb, 'c'); WriteLn(e - lb, e); if e - lb = 2 then WriteLn('two'); end;
begin
  StrPCopy(bf, 'MIX'); StrPCopy(r.b, 'four'); pr := @r; rows[1] := 'row'; one := 'abcde';
  p := @bf[2]; WriteLn(p - bf, ' ', bf - p); WriteLn(StrEnd(bf) - bf);
  if p - bf > 1 then WriteLn('gt'); n := p - bf; WriteLn(n, (p - bf) * 2);
  WriteLn(StrEnd(r.b) - r.b, StrEnd(pr^.b) - pr^.b);
  p := @rows[1][2]; WriteLn(p - rows[1]);
  WriteLn(StrPos(bf, 'X') - bf); WriteLn(Copy(bf, 1, StrScan(bf, 'X') - bf));
  p := bf + 1; WriteLn(p); p := r.b + 2; WriteLn(p); WriteLn((bf + 2) - (bf + 1)); WriteLn(p - (r.b + 1)); Loc;
end.
