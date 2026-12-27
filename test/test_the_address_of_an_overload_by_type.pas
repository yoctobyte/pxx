{ two routines }
{$mode objfpc}
procedure F(a: string); overload; begin WriteLn('S ', a); end;
procedure F(a: LongInt); overload; begin WriteLn('I ', a); end;
var p: procedure(a: LongInt); q: procedure(a: string); begin p := @F; p(3); q := @F; q('x'); end.
