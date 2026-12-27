{ [name] is the variable }
{$mode objfpc}{$asmmode intel}
function F(p: Pointer; n: PtrInt): PtrInt; begin asm mov rsi, [p]; mov rax, [n]; add rax, [rsi]; mov [Result], rax; end ['rsi', 'rax']; end;
function G(p: Pointer; n: PtrInt): PtrInt; begin asm mov rsi, p; mov rax, n; add rax, qword ptr [rsi]; mov Result, rax; end ['rsi', 'rax']; end;
var q: PtrInt; begin q := 40; writeln(F(@q, 2), G(@q, 3)); end.
