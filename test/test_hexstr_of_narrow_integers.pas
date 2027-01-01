program test_hexstr_of_narrow_integers; {$mode objfpc}{$H+} uses sysutils; var s: SmallInt; sh: ShortInt; b: Byte; w: Word; l: LongWord; i: Integer; e: (ea, eb);
function H(x: Int64; c: Integer): string; overload; begin result := 'n'; end; function H(x: LongInt; c: Integer): string; overload; begin result := 'i'; end;
function G(x: LongInt; c: Integer): string; overload; begin result := 'i'; end; function G(x: Int64; c: Integer): string; overload; begin result := 'n'; end; function G(x: Pointer): string; overload; begin result := 'p'; end;
begin s := -3; sh := -2; b := 1; w := 1; l := 1; i := 1; 
writeln(HexStr(s, 12), ' ', HexStr(sh, 12), ' ', System.HexStr(s, 12), ' ', BinStr(sh, 34));
writeln(FloatToStrF(1.5, ffExponent, 5, 0), ' ', FloatToStrF(1.5e10, ffExponent, 5, 0), ' ', FloatToStrF(1.5e-7, ffExponent, 5, 0), ' ', FloatToStrF(0.0, ffExponent, 5, 0), ' ', FloatToStrF(15.5, ffExponent, 5, 0), ' ', FloatToStrF(1.5e123, ffExponent, 5, 1), ' ', FloatToStrF(1.5, ffExponent, 5, 1)); end.
