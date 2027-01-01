program test_supports_of_classes_and_guids; {$mode objfpc}{$H+}
uses sysutils;
type IA = interface ['{11111111-2222-3333-4444-555555555501}'] function n: string; end; IB = interface ['{11111111-2222-3333-4444-555555555502}'] end; T = class(TInterfacedObject, IA) function n: string; destructor Destroy; override; end; U = class(T) end; V = class(TObject) end; TC = class of TObject;
function T.n: string; begin result := 'n'; end; destructor T.Destroy; begin inherited; end;
function mk: IUnknown; begin result := U.Create; end;
var o: T; a: IA; b: IB; i: IUnknown; g: TGUID; c: TC; arr: array[0..1] of TObject;
begin o := U.Create; i := o; arr[1] := o; g := IA; c := U;
 if supports(i, IA, a) then writeln(a.n); a := nil; supports(i, IA, a); writeln(a.n); supports(o, IB, b); writeln(b = nil); writeln(supports(i, g, a), a.n); writeln(supports(o, g, a), a.n); writeln(supports(i, IB, b), b = nil); writeln(supports(T, IA), supports(U, IA), supports(V, IA), supports(c, IA), supports(c, IB), supports(U, g)); writeln(supports(i, StringToGUID('{11111111-2222-3333-4444-555555555501}')), supports(o, g), supports(i, g)); writeln(supports(a, IA), supports(i, IA), supports(i, IB), supports(arr[1], IA), supports(arr[0], IA)); sysutils.supports(o, IA, a); writeln(a.n); writeln(sysutils.supports(arr[1], IB)); if supports(mk, IA, a) then writeln(a.n); a := nil; writeln(supports(mk, g)); writeln(supports(o.classtype, IA)); i := nil; writeln('end'); end.
