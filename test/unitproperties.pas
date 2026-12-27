{$mode objfpc}{$H+}
unit unitproperties;
interface
type TR = record a, b: Integer; end;
function GetN: Integer; procedure SetN(v: Integer); function GetR: TR; function GetIt(i: Integer): string; procedure SetIt(i: Integer; const s: string);
var Raw: Integer = 5;
property Num: Integer read GetN write SetN;
  Rec: TR read GetR;
  Items[i: Integer]: string read GetIt write SetIt;
implementation
var n: Integer; st: array[0..3] of string;
function GetN: Integer; begin GetN := n; end; procedure SetN(v: Integer); begin WriteLn('set ', v); n := v; end;
function GetR: TR; begin Result.a := 1; Result.b := n; end;
function GetIt(i: Integer): string; begin Result := st[i]; end; procedure SetIt(i: Integer; const s: string); begin st[i] := s; end;
begin Num := 3; Items[1] := 'one'; end.
