{ Assignment, arguments, results, as, Supports, GetInterface, arrays and records; who is counted. }
program i2;
{$mode objfpc}{$H+}
uses SysUtils, uunit_implements;
type
 TPlain = class private F: TCalc; FL: ILog; function GetL: ILog; public constructor Create(const t: string); destructor Destroy; override; end;
 TH2 = class(TInterfacedObject, ICalc, ILog) private F: TCalc; FK: ICalc; FL: ILog; function GetL: ILog; public constructor Create(const t: string); destructor Destroy; override; function Tag: string; property Calc: TCalc read F implements ICalc; property L: ILog read GetL implements ILog; end;
 TH3 = class(TH2) end;
constructor TPlain.Create(const t: string); begin end; destructor TPlain.Destroy; begin inherited; end; function TPlain.GetL: ILog; begin Result := FL; end;
constructor TH2.Create(const t: string); var c: TCalc; begin F := TCalc.Create; FK := F; F.FT := t + 'c'; c := TCalc.Create; c.FT := t + 'l'; FL := c; end;
destructor TH2.Destroy; begin WriteLn('host down'); inherited; end;
function TH2.Tag: string; begin Result := 'own'; end;
function TH2.GetL: ILog; begin Result := FL; end;
procedure Lg(l: ILog); begin l.Log('arg'); end;
procedure Lc(const l: ILog); begin l.Log('carg'); end;
function Ret(h: TH2): ILog; begin Result := h; end;
procedure Test(h: TH2);
var c: ICalc; l: ILog; o: TObject; u: IInterface; g: ILog; a: array[0..1] of ILog; r: record i: ILog; end;
begin
 c := h; WriteLn(c.Tag, c.Add(1, 2)); l := h; l.Log('a'); Lg(h); Lc(h); Ret(h).Log('ret');
 o := h; c := nil; c := o as ICalc; WriteLn(c.T); (o as ILog).Log('as'); (h as ILog).Log('has');
 if Supports(o, ILog, g) then g.Log('sup'); if Supports(h, ICalc, c) then WriteLn(c.Tag); WriteLn(o is ILog, h is ICalc);
 if h.GetInterface(ILog, g) then g.Log('gi'); a[1] := h; a[1].Log('arr'); r.i := h; r.i.Log('rec'); a[0] := a[1]; WriteLn(a[0] = l);
 l := nil; c := nil; g := nil; a[0] := nil; a[1] := nil; r.i := nil; WriteLn('leaving');
end;
var h: TH2;
begin h := TH2.Create('A'); Test(h); h.Free; WriteLn('--'); h := TH3.Create('B'); Test(h); h.Free; WriteLn('end'); end.
