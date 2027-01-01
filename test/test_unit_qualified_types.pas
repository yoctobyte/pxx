program test_unit_qualified_types;
{$mode objfpc}{$H+}
uses qualified_types_a_unit, qualified_types_b_unit;
type
  TA2 = qualified_types_a_unit.TArr; PR = ^qualified_types_a_unit.TRec; TSet1 = set of qualified_types_a_unit.TCol; TM = array[qualified_types_a_unit.TCol] of Integer;
  TH = record f: qualified_types_a_unit.TArr; s: qualified_types_a_unit.TStr; c: qualified_types_a_unit.TCol; r: qualified_types_a_unit.TRec; p: ^qualified_types_a_unit.TRec; d: array of qualified_types_a_unit.TRec; e: array[0..1] of qualified_types_a_unit.TArr; end;
  TO3 = class fa: qualified_types_a_unit.TArr; fr: qualified_types_a_unit.TRec; fs: qualified_types_a_unit.TStr; function M(const a: qualified_types_a_unit.TArr; r: qualified_types_a_unit.TRec; c: qualified_types_a_unit.TCol): qualified_types_a_unit.TRec; property P: qualified_types_a_unit.TRec read fr; end;
var aa: qualified_types_a_unit.TArr; s: qualified_types_a_unit.TStr; c: qualified_types_a_unit.TCol; r: qualified_types_a_unit.TRec; h: TH; a2: TA2; o: TO3; pr1: PR; ss: TSet1; mm: TM; dd: array of qualified_types_a_unit.TArr;
const kr: qualified_types_a_unit.TRec = (a: 77); ka: qualified_types_a_unit.TArr = (4, 5, 6);
function TO3.M(const a: qualified_types_a_unit.TArr; r: qualified_types_a_unit.TRec; c: qualified_types_a_unit.TCol): qualified_types_a_unit.TRec; var l: qualified_types_a_unit.TArr; begin l := a; Result.a := l[2] * 100 + r.a * 10 + Ord(c); end;
procedure V(var a: qualified_types_a_unit.TArr; out r: qualified_types_a_unit.TRec); begin a[0] := 9; r.a := 8; end;
begin
  aa[2] := 3; r.a := 4; s := 'abcdefghijk'; c := qualified_types_a_unit.blue; writeln(SizeOf(aa), ' ', SizeOf(s), ' ', SizeOf(c), ' ', SizeOf(r), ' ', SizeOf(qualified_types_a_unit.TArr), ' ', SizeOf(qualified_types_a_unit.TStr), ' ', SizeOf(qualified_types_a_unit.TRec), ' ', SizeOf(a2), ' ', SizeOf(h.f), ' ', SizeOf(h.s), ' ', SizeOf(h.r), ' ', SizeOf(mm), ' ', s, ' ', High(qualified_types_a_unit.TArr), ' ', Ord(High(qualified_types_a_unit.TCol)), ' ', High(aa));
  o := TO3.Create; writeln(o.M(aa, r, c).a, ' ', SizeOf(o.fa), ' ', SizeOf(o.fs), ' ', o.P.F); o.Free;
  V(aa, r); writeln(aa[0], r.a, kr.a, ka[1]); New(pr1); pr1^.a := 6; writeln(pr1^.a, qualified_types_a_unit.TRec(pr1^).a); Dispose(pr1); ss := [qualified_types_a_unit.red, qualified_types_a_unit.blue]; writeln(qualified_types_a_unit.red in ss, qualified_types_a_unit.green in ss); mm[qualified_types_a_unit.blue] := 2; writeln(mm[qualified_types_a_unit.blue], c); SetLength(dd, 2); dd[1][2] := 5; writeln(dd[1][2], SizeOf(dd[0])); SetLength(h.d, 2); h.d[1].a := 1; h.e[1][2] := 4; writeln(h.d[1].a, h.e[1][2], h.d[1].F);
end.
