{ method, var section }
{$mode delphi}{$asmmode intel}
type TC = class F: Integer; function Add(n: Integer): Integer; end;
function TC.Add(n: Integer): Integer;
asm
  mov rax, Self
  mov eax, [rax + 8]
  add eax, n
end;
function Lp(n: Integer): Integer;
var t: Integer;
asm
  mov t, 3
  mov eax, n
  add eax, t
  nop; cdq;
end;
function Sm(a, b: Int64): Int64; register; asm mov rax, a; add rax, b; end;
var c: TC;
begin c := TC.Create; c.F := 30; writeln(c.Add(4), Lp(5), Sm(6, 7)); c.Free; end.
