{ Everyday program. }
{$mode delphi}{$H+}
uses SysUtils, Classes, Math;
type
  TBase = class strict private FId: Integer; class var FNext: Integer; protected procedure DoLog(const s: string); virtual; public class constructor Init; constructor Create; overload; virtual; constructor Create(id: Integer); overload; property Id: Integer read FId; class property Next: Integer read FNext write FNext; end;
  TDer = class(TBase) private FLog: string; type TMode = (mA, mB); const Max = 3; protected procedure DoLog(const s: string); override; public Mode: TMode; constructor Create; override; destructor Destroy; override; procedure Fill(var a: array of Integer; from: Integer = Max); function Sum(const a: array of Integer): Integer; end;
class constructor TBase.Init; begin FNext := 100; end;
constructor TBase.Create; begin Create(FNext); Inc(FNext); end;
constructor TBase.Create(id: Integer); begin FId := id; DoLog('id' + IntToStr(id)); end;
procedure TBase.DoLog(const s: string); begin WriteLn('base ', s); end;
procedure TDer.DoLog(const s: string); begin FLog := FLog + s + ';'; if Length(FLog) > 12 then inherited DoLog(FLog); end;
constructor TDer.Create; begin inherited; Mode := mB; DoLog('der'); end;
destructor TDer.Destroy; begin DoLog('gone'); inherited; end;
procedure TDer.Fill(var a: array of Integer; from: Integer); var i: Integer; begin for i := Low(a) to High(a) do a[i] := from + i; end;
function TDer.Sum(const a: array of Integer): Integer; var i: Integer; begin Result := 0; for i in a do Inc(Result, i); end;
var d: TDer; b: TBase; a: array[5..8] of Integer; m: array[0..2, 0..1] of Integer; dyn: array of Integer; i: Integer; x: Extended; q: Int64; w: Word;
begin
  d := TDer.Create; b := TBase.Create(7); d.Fill(a); d.Fill(m[1], 10); SetLength(dyn, 3); d.Fill(dyn, -1); WriteLn(d.Sum(a), ' ', d.Sum(m[1]), ' ', d.Sum(dyn), ' ', d.Sum([1, 2, 3]), ' ', d.Sum(Slice(dyn, 2)), ' ', TBase.Next, ' ', d.Id, ' ', b.Id, ' ', Ord(d.Mode), ' ', Ord(TDer.TMode.mB), TDer.Max);
  b.Free; d.Free;
  x := 2.5; q := Round(x) + Trunc(-2.7) + Ceil(2.1) + Floor(-2.1); WriteLn(q, ' ', Int(-3.7):0:1, ' ', Frac(3.75):0:2, ' ', RoundTo(3.14159, -2):0:3, ' ', Power(2, 10):0:0, ' ', IfThen(q > 0, 1, 2), ' ', Max(3, q), ' ', EnsureRange(15, 0, 9));
end.
