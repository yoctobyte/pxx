{ The same through Self, with, interfaces and constructors. }
{$mode delphi}
uses SysUtils, Classes;
type
  TGetStr = function: string;
  TGetInt = function: Integer of object;
  TMaker = function: TObject of object;
  TList2 = class
    FI: Integer;
    FG: TGetInt; FQ: Integer;
    constructor Create(g: TGetInt; s: TGetStr); overload;
    constructor Create(i: Integer; const s: string); overload;
    function Next: Integer;
    procedure Run(g: TGetInt; n: Integer);
    procedure Test; virtual;
    procedure Show(const g: TGetInt);
    procedure Str(const s: string); overload;
    procedure Str(i: Integer); overload;
  end;
  TSub = class(TList2)
    constructor Make;
    procedure Test; override;
  end;
  IRun = interface procedure Go(f: TGetStr; g: TGetInt); end;
  TRun = class(TInterfacedObject, IRun) procedure Go(f: TGetStr; g: TGetInt); end;
function Name: string; begin Result := 'name'; end;
function Num: Integer; begin Result := 11; end;
constructor TList2.Create(g: TGetInt; s: TGetStr); begin FG := g; FI := 5; WriteLn('c1 ', s()); end;
constructor TList2.Create(i: Integer; const s: string); begin FI := i; WriteLn('c2 ', s); end;
function TList2.Next: Integer; begin Inc(FI); Result := FI; end;
procedure TList2.Run(g: TGetInt; n: Integer); begin while n > 0 do begin Write(g(), ' '); Dec(n); end; WriteLn; end;
procedure TList2.Show(const g: TGetInt); begin WriteLn('show ', g()); end;
procedure TList2.Str(const s: string); begin WriteLn('s ', s); end;
procedure TList2.Str(i: Integer); begin WriteLn('i ', i); end;
procedure TList2.Test; begin Run(Next, 3); Run(Self.Next, 1); Show(Next); Str(Next); Str(Name); end;
constructor TSub.Make; begin inherited Create(Next, Name); FG := Next; end;
procedure TSub.Test; begin inherited Test; WriteLn(FG()); end;
procedure TRun.Go(f: TGetStr; g: TGetInt); begin WriteLn(f(), g()); end;
procedure Free1(g: TGetInt; s: TGetStr); begin WriteLn(g(), s()); end;
function Twice(g: TGetInt): Integer; begin Result := g() + g(); end;
var a: TList2; b: TSub; r: IRun; h: TGetInt; arr: array[0..1] of TList2;
begin
  a := TList2.Create(3, Name); a.Test;
  b := TSub.Make; b.Test;
  r := TRun.Create; r.Go(Name, b.Next);
  Free1(a.Next, Name); WriteLn(Twice(a.Next), ' ', a.FI);
  arr[1] := a; Free1(arr[1].Next, Name); h := a.Next; Free1(h, Name); WriteLn(h());
  with b do Free1(Next, Name);
  a.Str(Num); a.Str(b.Next);
  a.Free; b.Free;
end.
