unit qualified_types_a_unit;
{$mode objfpc}{$H+}{$modeswitch advancedrecords}
interface
type
  TRec = record a: Integer; function F: string; end;
  TCol = (red, green, blue);
  TObj = class function N: string; virtual; class function K: string; type TIn = record z: Integer; end; var i: TIn; end;
  TArr = array[0..2] of Integer;
  TStr = string[5];
const lim = 10; nm = 'sa'; tab: array[0..1] of string = ('a0', 'a1');
var g: Integer = 1;
function Who: string; function Ov(x: Integer): string; overload; function Dual(x: string): string;
operator + (const a, b: TRec): TRec;
implementation
type TLoc = class function S: string; end;
var hid: Integer = 11;
function TLoc.S: string; begin Result := 'locA'; end;
function TRec.F: string; begin Result := 'A.F'; end;
function TObj.N: string; begin Result := 'A.N'; end;
class function TObj.K: string; begin Result := 'A.K' + ClassName; end;
function Who: string; var l: TLoc; begin l := TLoc.Create; Result := 'A' + l.S; Str(hid, Result); Result := 'A' + l.S + Result; l.Free; end;
function Ov(x: Integer): string; begin Result := 'A.int'; end;
function Dual(x: string): string; begin Result := 'A' + x; end;
operator + (const a, b: TRec): TRec; begin Result.a := a.a + b.a; end;
end.
