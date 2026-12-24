unit uown_math_names2; {$mode objfpc}{$H+}
interface
function Max(a, b: Integer): Integer;
function Norm(a: Integer): Integer;
implementation
uses math;
function Max(a, b: Integer): Integer; begin Result := 100 + math.Max(a, b); end;
function Norm(a: Integer): Integer; begin Result := -a; end;
end.
