{ A free generic function taking and returning TFPGList<T>. }
{$mode objfpc}
uses fgl;
type generic TP<T> = function(const x: T): Boolean;
generic function Flt<T>(l: specialize TFPGList<T>; p: specialize TP<T>): specialize TFPGList<T>; var x: T; begin Result := specialize TFPGList<T>.Create; for x in l do if p(x) then Result.Add(x); end;
function O(const x: Integer): Boolean; begin Result := Odd(x); end;
type TLI = specialize TFPGList<Integer>;
var a, b: TLI; begin a := TLI.Create; a.Add(1); a.Add(2); b := specialize Flt<Integer>(a, @O); WriteLn(b.Count); end.
