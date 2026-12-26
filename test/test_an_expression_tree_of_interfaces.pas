{ Everyday program. }
{$mode delphi}{$H+}
uses SysUtils, Classes, Generics.Collections;
type
  INode = interface ['{11111111-2222-3333-4444-555555555555}'] function Eval: Double; function ToStr: string; end;
  TNodeBase = class(TInterfacedObject, INode) function Eval: Double; virtual; abstract; function ToStr: string; reintroduce; virtual; abstract; end;
  TNum = class(TNodeBase) private V: Double; public constructor Create(x: Double); function Eval: Double; override; function ToStr: string; override; end;
  TBin = class(TNodeBase) private Op: Char; L, R: INode; public constructor Create(o: Char; const a, b: INode); function Eval: Double; override; function ToStr: string; override; destructor Destroy; override; end;
  EParse = class(Exception) Pos: Integer; constructor CreateAt(const m: string; p: Integer); end;
var Freed: Integer;
constructor TNum.Create(x: Double); begin V := x; end;
function TNum.Eval: Double; begin Result := V; end;
function TNum.ToStr: string; begin Result := FloatToStr(V); end;
constructor TBin.Create(o: Char; const a, b: INode); begin Op := o; L := a; R := b; end;
destructor TBin.Destroy; begin Inc(Freed); inherited; end;
function TBin.Eval: Double; begin case Op of '+': Result := L.Eval + R.Eval; '-': Result := L.Eval - R.Eval; '*': Result := L.Eval * R.Eval; else if R.Eval = 0 then raise EDivByZero.Create('div'); Result := L.Eval / R.Eval; end; end;
function TBin.ToStr: string; begin Result := '(' + L.ToStr + ' ' + Op + ' ' + R.ToStr + ')'; end;
constructor EParse.CreateAt(const m: string; p: Integer); begin inherited CreateFmt('%s at %d', [m, p]); Pos := p; end;
function Parse(const s: string): INode;
var p: Integer;
  function Expr(lvl: Integer): INode;
  const Ops: array[0..1] of set of Char = (['+', '-'], ['*', '/']);
  var c: Char; q: Integer;
  begin
    if lvl = 2 then
    begin
      if p > Length(s) then raise EParse.CreateAt('end', p);
      if s[p] = '(' then begin Inc(p); Result := Expr(0); if (p > Length(s)) or (s[p] <> ')') then raise EParse.CreateAt('no )', p); Inc(p); Exit; end;
      q := p; while (p <= Length(s)) and (s[p] in ['0'..'9', '.']) do Inc(p);
      if q = p then raise EParse.CreateAt('bad ' + s[p], p);
      Exit(TNum.Create(StrToFloat(Copy(s, q, p - q))));
    end;
    Result := Expr(lvl + 1);
    while (p <= Length(s)) and (s[p] in Ops[lvl]) do begin c := s[p]; Inc(p); Result := TBin.Create(c, Result, Expr(lvl + 1)); end;
  end;
begin p := 1; Result := Expr(0); if p <= Length(s) then raise EParse.CreateAt('junk', p); end;
const T: array[0..5] of string = ('1+2*3', '(1+2)*3-4/8', '2*(3', '7/(2-2)', '4+x', '1 2');
var s: string; n: INode;
begin
  for s in T do
    try n := Parse(s); WriteLn(n.ToStr, ' = ', n.Eval:0:3);
    except on e: EParse do WriteLn(e.Message, '|', e.Pos); on e: Exception do WriteLn(e.ClassName, ':', e.Message); end;
  n := nil; WriteLn(Freed);
end.
