{ p^, p[1], (p + 1)^ }
{$mode objfpc}
type TE = (x, y, z); PTE = ^TE; 
procedure E(p: PTE); var q: PTE; begin WriteLn(p^); q := p; WriteLn(q[1]); Inc(q); WriteLn(q^); WriteLn((q + 1)^); WriteLn(p[1]); end;
var b: array[0..2] of TE = (x, y, z); begin E(@b); E(@b[0]); end.
