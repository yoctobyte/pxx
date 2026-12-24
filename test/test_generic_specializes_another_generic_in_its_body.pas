{ Generic bodies: a nested old-style object with its own end, the word generic
  before a later declaration of the same section, and a specialization inside
  the unit that declares the generic. }
{$mode objfpc}
type generic TBox<T> = class V: T; function G: T; end;
     generic TOut<T> = class(specialize TBox<LongInt>) A: T; C: array[0..1] of specialize TBox<Word>; procedure P(x: specialize TBox<Byte>); end;
     TI = specialize TOut<string>;
function TBox.G: T; begin Result := V; end;
procedure TOut.P(x: specialize TBox<Byte>); begin WriteLn(x.G, A, V); end;
var o: TI; b: specialize TBox<Byte>;
begin o := TI.Create; o.A := 's'; o.V := 70000; b := specialize TBox<Byte>.Create; b.V := 7; o.P(b); o.C[0] := specialize TBox<Word>.Create; o.C[0].V := 9; WriteLn(o.C[0].G); end.
