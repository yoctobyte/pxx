{$mode delphi}
type TC<T> = class public type TArr = array of T; private F: TArr; public procedure Add(const v: T); end;
procedure TC<T>.Add(const v: T); begin SetLength(F, 1); F[0] := v; WriteLn(SizeOf(F[0])); end;
var i: TC<Integer>; o: TC<TObject>; d: TC<Double>; r: TC<string>;
begin i := TC<Integer>.Create; i.Add(5); o := TC<TObject>.Create; o.Add(nil); end.
