{ movntdq, movntps, align, local labels }
{$mode objfpc}{$asmmode intel}
var a: array[0..3] of Int64; b: array[0..9] of Int64; p, q: Pointer; i: Integer;
procedure Mv(s, d: Pointer); begin asm mov rsi, [s]; mov rdi, [d]; mov rcx, 2; align 16; @l: movdqu xmm9, [rsi]; movntdq [rdi], xmm9; movntps [rdi], xmm9; add rsi, 16; add rdi, 16; dec rcx; jnz @l; sfence; end ['rsi', 'rdi', 'rcx', 'xmm9']; end;
begin for i := 0 to 3 do a[i] := i * 11; p := @a; q := Pointer((PtrUInt(@b) + 15) and not PtrUInt(15)); Mv(p, q); for i := 0 to 3 do write(PInt64(q)[i], #32); writeln; end.
