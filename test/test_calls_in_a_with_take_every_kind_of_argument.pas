{ Defaults, array of const, conversions, routines. }
{$mode delphi}{$H+}
uses SysUtils, Classes;
type TOp = function(a, b: Integer): Integer; TN = class; 
TP = record X, Y: Integer; function Add(dx: Integer; dy: Integer = 5): TP; class function Mk(a: Integer): TP; static; procedure Inc1; class operator Implicit(i: Integer): TP; end;
TN = class V: Integer; Name: string; Kid: TN; function Ap(f: TOp; k: Integer = 3): Integer; function Fmt(const f: string; const a: array of const): string; function Sum(const a: array of Integer): Integer; virtual; function Me: TN; procedure SetP(const p: TP; const s: string = '-'); class function CName(k: Double): string; virtual; class function St(k: Double): Double; static; function Chars(p: PChar): Integer; procedure Vr(var i: Integer; out s: string); procedure OnE(e: TNotifyEvent); procedure Ev(S: TObject); end;
function TP.Add(dx, dy: Integer): TP; begin Result.X := X + dx; Result.Y := Y + dy; end; class function TP.Mk(a: Integer): TP; begin Result.X := a; Result.Y := -a; end; procedure TP.Inc1; begin Inc(X); end; class operator TP.Implicit(i: Integer): TP; begin Result.X := i; Result.Y := i; end;
function TN.Ap(f: TOp; k: Integer): Integer; begin Result := f(V, k); end; function TN.Fmt(const f: string; const a: array of const): string; begin Result := Name + Format(f, a); end;
function TN.Sum(const a: array of Integer): Integer; var i: Integer; begin Result := V; for i in a do Inc(Result, i); end; function TN.Me: TN; begin Result := Self; end; procedure TN.SetP(const p: TP; const s: string); begin V := p.X + p.Y; Name := Name + s; end;
class function TN.CName(k: Double): string; begin Result := ClassName + FloatToStr(k); end; class function TN.St(k: Double): Double; begin Result := k * 2; end; function TN.Chars(p: PChar): Integer; begin Result := StrLen(p); end; procedure TN.Vr(var i: Integer; out s: string); begin Inc(i, V); s := Name; end;
procedure TN.OnE(e: TNotifyEvent); begin e(Self); end; procedure TN.Ev(S: TObject); begin WriteLn('ev ', (S as TN).Name); end;
function Mul(a, b: Integer): Integer; begin Result := a * b; end;
var n: TN; p: TP; i: Integer; s: string; d: Double;
begin
  n := TN.Create; n.Kid := TN.Create; n.Kid.Name := 'kid'; n.V := 4; n.Name := 'n'; p := TP.Mk(2); i := 10;
  with n do begin
    WriteLn(Ap(Mul), Ap(Mul, 2), ' ', Fmt('%s/%d', ['a', 3]), ' ', Sum([1, 2]), Sum([]), ' ', Me.Me.V, Me.Kid.Name, ' ', CName(1), ' ', St(2):0:1, Chars('abc'));
    SetP(7); WriteLn(V, Name); SetP(p.Add(1), 'z'); WriteLn(V, Name); Vr(i, s); WriteLn(i, s); OnE(Ev); Me.Name := 'chg'; Kid.SetP(1); WriteLn(Name, Kid.Name, Kid.V); if Sum([1]) > 2 then Inc(V, Sum([2])); WriteLn(V); Me.Free;
  end;
  with p do begin WriteLn(Add(1).X, Add(1).Y, Add(1, 1).Add(1).Y, Mk(3).X); Inc1; WriteLn(X); end;
  with TStringList.Create do try Add('b'); Add('a'); Sort; AddStrings(['q', 'r']); WriteLn(CommaText, IndexOf('q'), Strings[0].Length); finally Free; end;
  with TP.Mk(4), n do begin WriteLn(Add(2).X); end;
end.
