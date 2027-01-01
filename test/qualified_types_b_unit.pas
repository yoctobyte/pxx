unit qualified_types_b_unit;
{$mode objfpc}{$H+}{$modeswitch advancedrecords}
interface
type
  TRec = record b: string; c: Double; function F: string; end;
  TCol = (black, red, white);
  TObj = class x: Integer; function N: string; virtual; class function K: string; type TIn = record z: string; end; var i: TIn; end;
  TArr = array[1..4] of Byte;
  TStr = string[9];
const lim = 20; nm = 'sb'; tab: array[0..1] of string = ('b0', 'b1');
var g: Integer = 2;
function Who: string; function Ov(x: string): string; overload; function Dual(x: string): string;
operator + (const a, b: TRec): TRec;
implementation
type TLoc = class function S: string; end;
var hid: Integer = 22;
function TLoc.S: string; begin Result := 'locB'; end;
function TRec.F: string; begin Result := 'B.F'; end;
function TObj.N: string; begin Result := 'B.N'; end;
class function TObj.K: string; begin Result := 'B.K' + ClassName; end;
function Who: string; var l: TLoc; begin l := TLoc.Create; Str(hid, Result); Result := 'B' + l.S + Result; l.Free; end;
function Ov(x: string): string; begin Result := 'B.str'; end;
function Dual(x: string): string; begin Result := 'B' + x; end;
operator + (const a, b: TRec): TRec; begin Result.b := a.b + b.b; Result.c := 0; end;
end.
