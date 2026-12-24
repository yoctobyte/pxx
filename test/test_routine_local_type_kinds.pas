program test_routine_local_type_kinds;
{ The same type name declared by several routines, as every kind of type; the
  values of a routine's own enumeration; a routine's own specializations. }
{$mode objfpc}{$H+}
type
  generic TBox<T> = record v: T; end;
  TG = record w: Integer; end;
  TT = array[0..4] of Word;
procedure A;
type TE = (one, two, three); TT = (x1, x2);
var e: TE; t: TT;
begin e := two; t := x2; WriteLn(Ord(e), Ord(t), Ord(High(TE)), SizeOf(TT)); end;
procedure B;
type TE = (three, two, one, zero); TT = TG;
  procedure C;
  type TE = array[1..3] of Byte; TT = string[5];
  var e: TE; t: TT;
  begin e[3] := 4; t := 'ab'; WriteLn(e[3], High(e), t, SizeOf(TT)); end;
var e: TE; t: TT;
begin e := one; t.w := 77; WriteLn(Ord(e), Ord(three), Ord(High(TE)), t.w); C; end;
procedure D;
type TB = specialize TBox<Integer>;
var b: TB;
begin b.v := 70000; WriteLn(b.v, SizeOf(TB)); end;
procedure E;
type TB = specialize TBox<Byte>;
  procedure F;
  type TB = array of TT;
  var b: TB;
  begin SetLength(b, 2); b[1][4] := 5; WriteLn(b[1][4], Length(b), SizeOf(TT)); end;
var b: TB;
begin b.v := 200; WriteLn(b.v, SizeOf(TB)); F; end;
var t: TT;
begin A; B; D; E; t[4] := 1; WriteLn(High(t), SizeOf(TT)); end.
