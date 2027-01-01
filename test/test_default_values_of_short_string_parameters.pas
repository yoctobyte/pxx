program test_default_values_of_short_string_parameters; {$mode objfpc}{$H+}
type S5 = string[5]; TS = set of (za, zb, zc); R = record a: Integer; end;
procedure a1(const e: S5 = 'five5'); begin writeln(e, length(e)); end;
procedure a2(e: S5 = 'five5'); begin writeln(e, length(e)); end;
procedure a3(const e: ShortString = 'five5'); begin writeln(e, length(e)); end;
procedure a4(e: S5 = 'toolong'); begin writeln(e, length(e)); end;
procedure a5(e: Char = 'x'); begin writeln(e); end;
procedure a6(const e: WideString = 'w'); begin writeln(e); end;
procedure a7(e: PChar = 'pc'); begin writeln(e); end;
procedure a8(e: TS = [za, zc]); begin writeln(za in e, zb in e); end;
procedure a9(e: Double = 1.5; f: Int64 = -3; g: Boolean = true); begin writeln(e:0:1, f, g); end;
type T = class procedure m(const e: S5 = 'mm'); virtual; end;
procedure T.m(const e: S5 = 'mm'); begin writeln(e); end;
begin a1; a2; a3; a4; a5; a6; a7; a8; a9; with T.Create do begin m; free; end; end.
