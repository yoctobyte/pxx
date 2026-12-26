{ const, var and out without a type. }
{$mode objfpc}{$H+}
type TCmp = function(const a, b): Integer; TMv = procedure(const s; var d; n: SizeInt); TEv = procedure(const x; n: Integer) of object; TO1 = class Sum: Integer; procedure Go(const x; n: Integer); end; TRec = record c: TCmp; ev: TEv; end; TOut = procedure(out x); TArr = array[0..2] of Integer;
procedure TO1.Go(const x; n: Integer); begin Inc(Sum, PInteger(@x)^ * n); end;
function CI(const a, b): Integer; begin Result := Integer(a) - Integer(b); end; function CS(const a, b): Integer; begin if string(a) < string(b) then Result := -1 else Result := Ord(string(a) > string(b)); end; procedure Mv(const s; var d; n: SizeInt); begin Move(s, d, n); end; procedure Z(out x); begin Integer(x) := 77; end;
procedure Sort(var a; n, sz: Integer; c: TCmp; mv: TMv); var b: array[0..999] of Byte absolute a; t: array[0..63] of Byte; i, j: Integer; begin for i := 0 to n - 2 do for j := 0 to n - 2 - i do if c(b[j * sz], b[(j + 1) * sz]) > 0 then begin mv(b[j * sz], t, sz); mv(b[(j + 1) * sz], b[j * sz], sz); mv(t, b[(j + 1) * sz], sz); end; end;
function Twice(f: TCmp; const x, y): Integer; begin Result := 2 * f(x, y); end;
var ia: TArr = (5, 2, 9); sa: array[0..2] of string = ('pear', 'fig', 'apple'); o: TO1; r: TRec; i: Integer; z1: TOut; s: string; d: Double; f: TCmp;
begin Sort(ia, 3, 4, @CI, @Mv); for i in ia do Write(i, ' '); Sort(sa, 3, SizeOf(string), @CS, @Mv); for s in sa do Write(s, ' '); WriteLn; o := TO1.Create; r.ev := @o.Go; r.c := @CI; i := 4; r.ev(i, 3); r.ev(ia[1], 2); r.ev(ia, 1); WriteLn(o.Sum, ' ', r.c(ia[2], ia[0]), Twice(@CI, ia[1], i)); z1 := @Z; z1(ia[0]); WriteLn(ia[0]); f := @CS; WriteLn(f(sa[0], sa[1])); d := 1.5; Mv(d, o.Sum, 4); WriteLn(o.Sum); o.Free; end.
