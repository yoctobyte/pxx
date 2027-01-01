program test_method_that_tests_self_for_nil;
{$mode objfpc}{$H+}
type T = class V: Integer; function Who: string; function N: Integer; procedure P; function Q: Boolean; end;
  generic TG<X> = class F: X; function E: Boolean; end; TGI = specialize TG<Integer>;
function T.Who: string; begin if Self = nil then Result := 'nil' else Result := 'inst'; end; function T.N: Integer; begin if Self = nil then Result := -1 else Result := V; end; procedure T.P; begin writeln(Self = nil); end;
function T.Q: Boolean; function In1: Integer; begin Result := 1; end; begin Result := Assigned(Self) and (In1 = 1); end;
function TG.E: Boolean; begin Result := nil <> Self; end;
var g: TGI; o: T; s: string;
begin o := nil; writeln(o.N); o.P; writeln(T(nil).N); T(nil).P; s := o.Who; writeln(s); writeln(o.Who); writeln(T(nil).Who); s := T(nil).Who; writeln(s, s + o.Who); g := nil; writeln(o.Q, g.E); g := TGI.Create; o := T.Create; writeln(o.Q, g.E); g.Free; o.Free; end.
