unit uown_math_names; {$mode objfpc}{$H+}
interface
function Sum(const a: array of Double): Double;
function Q(x: Double): Double;
implementation
function Sum(const a: array of Double): Double; begin Result := 1000 + a[0]; end;
function Q(x: Double): Double; begin Result := Sqrt(x); end;
end.
