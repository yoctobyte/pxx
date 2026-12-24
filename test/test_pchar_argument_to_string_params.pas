{$mode objfpc}{$H+}
program test_pchar_argument_to_string_params;
type TS7 = string[7]; TC = class procedure P(const x: string); procedure R(x: TS7; n: Integer); function V(x: string): string; end;
procedure TC.P(const x: string); begin WriteLn(x, Length(x)); end;
procedure TC.R(x: TS7; n: Integer); begin WriteLn(x, Length(x), n); end;
function TC.V(x: string): string; begin x := x + '!'; Result := x; end;
procedure R(x: TS7); begin WriteLn(x, Length(x)); end;
procedure CR(const x: TS7); begin WriteLn(x, Length(x)); end;
procedure S(const x: ShortString; y: string); begin WriteLn(x, y); end;
var o: TC; pc: PChar; n: PChar; r1: record p: PChar; end; a: string;
function G: PChar; begin G := pc + 3; end;
begin pc := 'hello'; n := nil; r1.p := pc; o := TC.Create; a := 'ansi';
o.P(pc + 2); o.R(pc, 1); o.R(pc + 1, 2); o.R('ab', 3); R(pc + 1); R(pc); CR(pc); S(pc, pc); S(r1.p, G); o.P(r1.p); o.P(G); WriteLn(o.V(G)); R(n); o.P(PChar(a)); end.
