{ property C: I read FC implements I, in a unit and in the program. }
program i1;
{$mode objfpc}{$H+}
uses SysUtils, uunit_implements;
type
 TH2 = class(TInterfacedObject, ICalc, ILog) private F: TCalc; FL: ILog; function GetL: ILog; public constructor Create; destructor Destroy; override; function Tag: string; property Calc: TCalc read F implements ICalc; property L: ILog read GetL implements ILog; end;
 TH3 = class(TH2) end;
constructor TH2.Create; var c: TCalc; begin F := TCalc.Create; F.FT := 'h2'; c := TCalc.Create; c.FT := 'lg'; FL := c; end;
destructor TH2.Destroy; begin F.Free; inherited; end;
function TH2.Tag: string; begin Result := 'own'; end;
function TH2.GetL: ILog; begin Result := FL; end;
procedure Run(const c: ICalc);
var x, y: Integer;
begin
 x := 1; y := 2; c.Swap(x, y); WriteLn(c.Tag, ' ', c.T, ' ', x, y, ' ', c.Add(3, 4), ' ', c.Add('s', 5), ' ', c.Add('d'), ' ', c.Sum([1, 2, 3]), ' ', c.Rec(nil)); c.None;
end;
var h: TUHost; c: ICalc; l: ILog; h2: TH2;
begin
 h := TUHost.Create('u'); c := h; Run(c); c := nil;
 h2 := TH3.Create; l := h2; l.Log('x');
 l := nil; WriteLn('end');
end.
