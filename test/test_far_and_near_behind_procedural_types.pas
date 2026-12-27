{ types, variables, fields }
{$mode objfpc}{$H+}
type TP = procedure(x: Integer); far; TF = function(x: Integer): Integer; far;
function G(x: Integer): Integer; far;
begin G := x + 1; end;
var f: function(x: Integer): Integer; h: TF; k: function(x: Integer): Integer; cdecl = nil; r: record m: function(x: Integer): Integer; n: Integer; end;
begin f := @G; h := @G; r.m := @G; WriteLn(f(1), h(2), r.m(3), Assigned(k)); end.
