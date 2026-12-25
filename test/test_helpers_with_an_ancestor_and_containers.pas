{ type helper(TBase) for T, a class helper reading indexed properties. }
{$mode objfpc}{$H+}{$modeswitch typehelpers}{$modeswitch advancedrecords}
uses SysUtils, Classes, Contnrs, Types;
type
  TIH = type helper for Integer function Twice: Integer; function ToStr: string; class function Cnt: Integer; static; end;
  TSH = type helper(TStringHelper) for string function Rev: string; end;
  TOH = class helper for TStringList function Joined(const sep: string): string; end;
  IA = interface ['{11111111-2222-3333-4444-555555555555}'] procedure A; function GetN: Integer; property N: Integer read GetN; end;
  IB = interface(IA) ['{11111111-2222-3333-4444-555555555556}'] procedure B; end;
  TX = class(TInterfacedObject, IA, IB) FN: Integer; procedure A; procedure B; function GetN: Integer; destructor Destroy; override; end;
  TArr = array of Integer;
function TIH.Twice: Integer; begin Result := Self * 2; end; function TIH.ToStr: string; begin Result := '<' + IntToStr(Self) + '>'; end; class function TIH.Cnt: Integer; begin Result := 77; end;
function TSH.Rev: string; var c: Char; begin Result := ''; for c in Self do Result := c + Result; end;
function TOH.Joined(const sep: string): string; var i: Integer; begin Result := ''; for i := 0 to Count - 1 do begin if i > 0 then Result += sep; Result += Strings[i]; end; end;
procedure TX.A; begin WriteLn('A', FN); Inc(FN); end; procedure TX.B; begin WriteLn('B', FN); end; function TX.GetN: Integer; begin Result := FN; end; destructor TX.Destroy; begin WriteLn('gone'); inherited; end;
function Sum(const a: array of Integer): Integer; var i: Integer; begin Result := 0; for i in a do Inc(Result, i); end;
procedure Fill(var a: TArr; n: Integer); begin SetLength(a, n); while n > 0 do begin Dec(n); a[n] := n; end; end;
procedure Test; var x: IA; y: IB; begin x := TX.Create; x.A; if Supports(x, IB, y) then y.B; WriteLn(x.N, x is TX, (x as TX).FN); x := nil; WriteLn('x nil'); end;
var i: Integer; s: string; sl: TStringList; a, b: TArr; ol: TObjectList; q: TQueue; st: TObjectStack; r: TRect; p: TPoint; hl: TFPHashList; bits: TBits;
begin
  i := 21; WriteLn(i.Twice, i.ToStr, Integer.Cnt); s := 'abc'; WriteLn(s.Rev, s.ToUpper, 'x,y'.Split([','])[1], s.IndexOf('c'), s.Substring(1), s.PadLeft(5, '.'), s.Contains('b'), s.Replace('b', 'zz'), s.Length);
  sl := TStringList.Create; sl.AddStrings(['p', 'q', 'r']); WriteLn(sl.Joined('+')); sl.Free;
  Test; Fill(a, 5); b := Copy(a, 1, 3); b[0] := 100; WriteLn(Sum(a), ' ', Sum(b), ' ', Sum([1, 2, 3]), Sum(a[1..2])); Insert(9, a, 2); Delete(a, 0, 1); a := Concat(a, b); for i in a do Write(i, ' '); WriteLn;
  ol := TObjectList.Create(True); ol.Add(TStringList.Create); WriteLn(ol.Count, ol[0].ClassName); ol.Free;
  q := TQueue.Create; q.Push(@i); q.Push(nil); WriteLn(q.Count, q.Pop = @i); q.Free; st := TObjectStack.Create; st.Push(nil); WriteLn(st.AtLeast(1), st.AtLeast(2)); st.Free;
  r := Rect(1, 2, 11, 22); p := Point(5, 5); WriteLn(PtInRect(r, p), r.Width, r.Height, r.CenterPoint.X, p.X, r.Contains(p)); r.Offset(1, 1); r.Inflate(1, 1); WriteLn(r.Left, r.Bottom);
  hl := TFPHashList.Create; hl.Add('k', @i); WriteLn(hl.Find('k') = @i, hl.FindIndexOf('z'), hl.NameOfIndex(0)); hl.Free;
  bits := TBits.Create(10); bits[3] := True; WriteLn(bits[3], bits.OpenBit, bits.Size >= 10); bits.Free;
end.
