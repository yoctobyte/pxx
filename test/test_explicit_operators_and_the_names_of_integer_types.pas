program test_explicit_operators_and_the_names_of_integer_types; {$mode objfpc}{$modeswitch advancedrecords}
type TV = record x, y: SmallInt; class operator explicit(a: TV): Integer; end; T8 = record p, q: LongInt; class operator explicit(a: T8): Int64; class operator explicit(a: T8): Byte; class operator explicit(a: T8): Char; end;
class operator TV.explicit(a: TV): Integer; begin result := a.x * 100 + a.y; end; class operator T8.explicit(a: T8): Int64; begin result := a.p + a.q; end; class operator T8.explicit(a: T8): Byte; begin result := 7; end; class operator T8.explicit(a: T8): Char; begin result := 'z'; end;
var a: TV; b: T8; c: array[0..1] of TV;
begin a.x := 1; a.y := 2; b.p := 3; b.q := 4; c[1] := a; write(Integer(a), ' ', LongInt(a), ' ', LongInt(c[1]), ' ', Int64(b), ' ', Byte(b), ' ', Char(b)); writeln; end.
