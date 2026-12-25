unit uunit_implements;
{$mode objfpc}{$H+}
interface
type
 IBase = interface ['{A1111111-2222-3333-4444-555555555501}'] function Tag: string; end;
 ICalc = interface(IBase) ['{A1111111-2222-3333-4444-555555555502}']
   function Add(a, b: Integer): Integer; overload; function Add(const s: string; n: Integer = 7): string; overload;
   procedure Swap(var x, y: Integer); function Sum(const v: array of Integer): Integer; procedure None; function Rec(r: TObject): Boolean;
   property T: string read Tag; end;
 ILog = interface ['{A1111111-2222-3333-4444-555555555503}'] procedure Log(const s: string); end;
 TCalc = class(TInterfacedObject, ICalc, IBase, ILog) FT: string; function Tag: string; function Add(a, b: Integer): Integer; overload; function Add(const s: string; n: Integer = 7): string; overload; procedure Swap(var x, y: Integer); function Sum(const v: array of Integer): Integer; procedure None; function Rec(r: TObject): Boolean; procedure Log(const s: string); destructor Destroy; override; end;
 TUHost = class(TInterfacedObject, ICalc) private FC: ICalc; public constructor Create(const t: string); property C: ICalc read FC implements ICalc; end;
implementation
uses SysUtils;
function TCalc.Tag: string; begin Result := 'tag ' + FT; end;
function TCalc.Add(a, b: Integer): Integer; begin Result := a + b; end;
function TCalc.Add(const s: string; n: Integer): string; begin Result := s + IntToStr(n); end;
procedure TCalc.Swap(var x, y: Integer); var t: Integer; begin t := x; x := y; y := t; end;
function TCalc.Sum(const v: array of Integer): Integer; var i: Integer; begin Result := 0; for i := 0 to High(v) do Result := Result + v[i]; end;
procedure TCalc.None; begin WriteLn('none ', FT); end;
function TCalc.Rec(r: TObject): Boolean; begin Result := r is TCalc; end;
procedure TCalc.Log(const s: string); begin WriteLn('log ', FT, ' ', s); end;
destructor TCalc.Destroy; begin WriteLn('free ', FT); inherited; end;
constructor TUHost.Create(const t: string); var k: TCalc; begin k := TCalc.Create; k.FT := t; FC := k; end;
end.
