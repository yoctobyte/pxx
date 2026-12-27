{ @1 and @@1; asm without assembler }
{$mode delphi}{$asmmode intel}
function Fac(n: Integer): Integer; asm mov ecx, n; mov eax, 1; @1: cmp ecx, 1; jle @@done; imul eax, ecx; dec ecx; jmp @1; @@done: end;
function Cnt(p: PChar): Integer; begin asm mov rdi, p; xor eax, eax; @@1: cmp byte ptr [rdi], 0; je @@2; inc eax; inc rdi; jmp @@1; @@2: mov Result, eax; end ['rdi', 'rax']; end;
begin writeln(Fac(5), ' ', Cnt('hello')); end.
