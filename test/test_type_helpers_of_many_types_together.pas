{ Helpers for string, Integer, an enumeration, a record, a class and an array side by side. }
program ya1;
{$mode objfpc}{$H+}{$modeswitch typehelpers}{$modeswitch advancedrecords}
uses SysUtils, Classes, Types;
type
  TStrH = type helper for string function Rev: string; function Words: TStringDynArray; class function Rep(const s: string; n: Integer): string; static; end;
  TIntH = type helper for Integer function Hex: string; procedure Bump(by: Integer = 1); function Between(a, b: Integer): Boolean; end;
  TListH = class helper for TList function SumAll: PtrInt; procedure AddInt(i: PtrInt); end; TPtH = record helper for TPoint function Man: Integer; class function At(x, y: Integer): TPoint; static; end;
  TDayE = (mo, tu, we); TDayH = type helper for TDayE function Name: string; function Next: TDayE; end; TArrH = type helper for TStringDynArray function Join(const d: string): string; end; TDblH = type helper for Double function R2: string; end;
function TStrH.Rev: string; var i: Integer; begin SetLength(Result, Length(Self)); for i := 1 to Length(Self) do Result[Length(Self) - i + 1] := Self[i]; end;
function TStrH.Words: TStringDynArray; var l: TStringList; i: Integer; begin l := TStringList.Create; try l.Delimiter := ' '; l.StrictDelimiter := True; l.DelimitedText := Self; SetLength(Result, l.Count); for i := 0 to l.Count - 1 do Result[i] := l[i]; finally l.Free; end; end;
class function TStrH.Rep(const s: string; n: Integer): string; begin Result := ''; while n > 0 do begin Result += s; Dec(n); end; end;
function TIntH.Hex: string; begin Result := IntToHex(Self, 4); end; procedure TIntH.Bump(by: Integer); begin Self := Self + by; end; function TIntH.Between(a, b: Integer): Boolean; begin Exit((Self >= a) and (Self <= b)); end;
function TListH.SumAll: PtrInt; var i: Integer; begin Result := 0; for i := 0 to Count - 1 do Inc(Result, PtrInt(Items[i])); end; procedure TListH.AddInt(i: PtrInt); begin Add(Pointer(i)); end;
function TPtH.Man: Integer; begin Result := Abs(X) + Abs(Y); end; class function TPtH.At(x, y: Integer): TPoint; begin Result := Point(x, y); end;
function TDayH.Name: string; begin WriteStr(Result, Self); end; function TDayH.Next: TDayE; begin if Self = High(TDayE) then Result := Low(TDayE) else Result := Succ(Self); end;
function TArrH.Join(const d: string): string; var i: Integer; begin Result := ''; for i := 0 to High(Self) do begin if i > 0 then Result += d; Result += Self[i]; end; end; function TDblH.R2: string; begin Str(Self:0:2, Result); end;
type TBox = record N: Integer; S: string; A: array[0..1] of Integer; D: TDayE; end; TCl = class F: Integer; G: TBox; function GetP: string; property P: string read GetP; end; function TCl.GetP: string; begin Result := 'prop'; end;
var s: string; i: Integer; l: TList; p: TPoint; d: TDayE; b: TBox; c: TCl; x: Double; ar: array of Integer;
begin
  s := 'abc def'; WriteLn(s.Rev, 'lit'.Rev, s.Words.Join('-'), s.Rev.Rev, string.Rep('xy', 3), (s + '!').Rev); i := 10; i.Bump; i.Bump(5); WriteLn(i, i.Hex, i.Between(1, 20)); b.N := 1; b.N.Bump(4); b.A[1].Bump(7); c := TCl.Create; c.F.Bump(3); c.G.N.Bump; c.G.S := 'gs'; WriteLn(b.N, b.A[1], c.F, c.G.N, c.G.S.Rev, c.P.Rev); SetLength(ar, 2); ar[1].Bump(9); WriteLn(ar[1], ar[1].Hex);
  l := TList.Create; l.AddInt(4); l.AddInt(6); WriteLn(l.SumAll, l.Count); l.Free; p := TPoint.At(3, -4); WriteLn(p.Man, TPoint.At(1, 1).Man); d := we; WriteLn(d.Name, d.Next.Name, mo.Next.Next.Name, TDayE(1).Name); b.D := tu; WriteLn(b.D.Name); x := 2.345; WriteLn(x.R2, (x * 2).R2); with b do begin S := 'wi'; WriteLn(S.Rev, N.Hex); end; for i in [1, 5, 9] do if i.Between(2, 9) then Write(i.Hex, ' '); WriteLn; c.Free;
end.
