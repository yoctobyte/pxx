{ Everyday program. }
{$mode delphi}
uses SysUtils, Classes, Generics.Collections, Generics.Defaults;
type
  TKind = (kNum, kAdd, kMul, kNeg, kVar);
  TNode = class abstract
  strict private class var FCount: Integer;
  protected function GetKind: TKind; virtual; abstract;
  public constructor Create; destructor Destroy; override;
    function Eval(const env: TDictionary<string, Double>): Double; virtual; abstract;
    function ToString: string; override;
    property Kind: TKind read GetKind; class property Count: Integer read FCount; end;
  TNum = class(TNode) private FV: Double; protected function GetKind: TKind; override; public constructor Create(v: Double); function Eval(const env: TDictionary<string, Double>): Double; override; function ToString: string; override; end;
  TVarN = class(TNode) private FN: string; protected function GetKind: TKind; override; public constructor Create(const n: string); function Eval(const env: TDictionary<string, Double>): Double; override; function ToString: string; override; end;
  TBin = class(TNode) private L, R: TNode; protected function GetKind: TKind; override; public Op: Char; constructor Create(o: Char; a, b: TNode); destructor Destroy; override; function Eval(const env: TDictionary<string, Double>): Double; override; function ToString: string; override; end;
  TParser2 = class private FS: string; FP: Integer; function Peek: Char; function Term: TNode; function Factor: TNode; public function Parse(const s: string): TNode; function Expr: TNode; end;
constructor TNode.Create; begin inherited; Inc(FCount); end;
destructor TNode.Destroy; begin Dec(FCount); inherited; end;
function TNode.ToString: string; begin Result := '?' + ClassName; end;
constructor TNum.Create(v: Double); begin inherited Create; FV := v; end;
function TNum.GetKind: TKind; begin Result := kNum; end;
function TNum.Eval(const env: TDictionary<string, Double>): Double; begin Result := FV; end;
function TNum.ToString: string; begin Result := FloatToStr(FV); end;
constructor TVarN.Create(const n: string); begin inherited Create; FN := n; end;
function TVarN.GetKind: TKind; begin Result := kVar; end;
function TVarN.Eval(const env: TDictionary<string, Double>): Double; begin if not env.TryGetValue(FN, Result) then raise Exception.CreateFmt('unknown "%s"', [FN]); end;
function TVarN.ToString: string; begin Result := FN; end;
constructor TBin.Create(o: Char; a, b: TNode); begin inherited Create; Op := o; L := a; R := b; end;
destructor TBin.Destroy; begin L.Free; R.Free; inherited; end;
function TBin.GetKind: TKind; begin case Op of '+', '-': Result := kAdd; else Result := kMul; end; end;
function TBin.Eval(const env: TDictionary<string, Double>): Double; begin case Op of '+': Exit(L.Eval(env) + R.Eval(env)); '-': Exit(L.Eval(env) - R.Eval(env)); '*': Exit(L.Eval(env) * R.Eval(env)); '/': begin if R.Eval(env) = 0 then raise EDivByZero.Create('div'); Exit(L.Eval(env) / R.Eval(env)); end; end; Result := 0; end;
function TBin.ToString: string; begin Result := '(' + L.ToString + Op + R.ToString + ')'; end;
function TParser2.Peek: Char; begin while (FP <= Length(FS)) and (FS[FP] = ' ') do Inc(FP); if FP > Length(FS) then Result := #0 else Result := FS[FP]; end;
function TParser2.Factor: TNode; var st: Integer; begin case Peek of '(': begin Inc(FP); Result := Expr; if Peek <> ')' then begin Result.Free; raise Exception.Create('expected )'); end; Inc(FP); end; '0'..'9': begin st := FP; while CharInSet(Peek, ['0'..'9', '.']) do Inc(FP); Result := TNum.Create(StrToFloat(Trim(Copy(FS, st, FP - st)))); end; 'a'..'z', 'A'..'Z', '_': begin st := FP; while (FP <= Length(FS)) and CharInSet(FS[FP], ['a'..'z', 'A'..'Z', '0'..'9', '_']) do Inc(FP); Result := TVarN.Create(Copy(FS, st, FP - st)); end; else raise Exception.CreateFmt('unexpected %s at %d', [QuotedStr(Peek), FP]); end; end;
function TParser2.Term: TNode; var o: Char; begin Result := Factor; while Peek in ['*', '/'] do begin o := Peek; Inc(FP); Result := TBin.Create(o, Result, Factor); end; end;
function TParser2.Expr: TNode; var o: Char; begin Result := Term; while Peek in ['+', '-'] do begin o := Peek; Inc(FP); Result := TBin.Create(o, Result, Term); end; end;
function TParser2.Parse(const s: string): TNode; begin FS := s; FP := 1; Result := Expr; if Peek <> #0 then begin FreeAndNil(Result); raise Exception.Create('trailing ' + Copy(FS, FP, MaxInt)); end; end;
var p: TParser2; env: TDictionary<string, Double>; t: string; n: TNode; h: TDictionary<TKind, Integer>; k: TKind; c: Integer;
begin
  p := TParser2.Create; env := TDictionary<string, Double>.Create; h := TDictionary<TKind, Integer>.Create;
  try
    env.Add('x', 2.5); env.AddOrSetValue('y_1', 4); env.AddOrSetValue('z', 0);
    for t in TArray<string>.Create('1+2*3', '(x + y_1) * 2', 'x/z', 'q', '1 2', '(1', '7/2-x', '$') do
      try n := p.Parse(t); try if not h.TryGetValue(n.Kind, c) then c := 0; h.AddOrSetValue(n.Kind, c + 1); WriteLn(n.ToString, ' = ', FloatToStr(n.Eval(env)), ' nodes ', TNode.Count); finally n.Free; end; except on e: EDivByZero do WriteLn('div0 ', e.Message); on e: Exception do WriteLn(e.ToString); end;
    for k := Low(TKind) to High(TKind) do if h.ContainsKey(k) then Write(Ord(k), ':', h[k], ' '); WriteLn(TNode.Count);
  finally h.Free; env.Free; p.Free; end;
end.
