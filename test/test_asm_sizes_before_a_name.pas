{ dword ptr name }
{$mode objfpc}{$asmmode intel}
var g: LongInt = 7; b: Byte;
function H(a, c: LongInt): LongInt; var l: Word; begin l := 3; asm mov eax, dword ptr [a]; add eax, [c]; add eax, dword ptr g; add eax, [g]; mov cl, byte ptr l; mov b, cl; mov [Result], eax; end ['rax', 'rcx']; end;
begin writeln(H(1, 2), b); end.
