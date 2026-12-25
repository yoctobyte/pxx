{ ...from a unit, with constructors; each class creates its own. }
{$mode objfpc}{$H+}
uses uunit_nested_specs;
type A1 = specialize TL<Integer>; A2 = specialize TL<string>; B1 = specialize TO2<Integer>; B2 = specialize TO2<Double>; VI = specialize TV<Integer>; VS = specialize TV<string>;
var x: A1; y: A2; z: B1; i, j: VI; s: VS; n: TInner; m: TInner2;
begin x := A1.Create; x.A := 5; WriteLn(x.GetE.MoveNext); y := A2.Create; y.A := 'str'; WriteLn(y.GetE.MoveNext); z := B1.Create; z.A := 9; WriteLn(z.GetE.MoveNext); i.x := 4; j := i + i; WriteLn(j.x); s.x := 'a'; s := s + s; WriteLn(s.x); n := TInner.Create; n.Go; m := TInner2.Create; m.Go; end.
