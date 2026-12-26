{ Everyday program. }
{$mode objfpc}{$H+}{$interfaces corba}
uses SysUtils, Classes, fgl;
type
  IVisitor = interface ['vis'] procedure VisitNum(n: Integer); procedure VisitOp(c: Char; l, r: TObject); end;
  TNode = class abstract procedure Accept(v: IVisitor); virtual; abstract; end;
  TNum = class(TNode) V: Integer; constructor Create(x: Integer); procedure Accept(vis: IVisitor); override; end;
  TOpNode = class(TNode) C: Char; L, R: TNode; constructor Create(ac: Char; al, ar: TNode); destructor Destroy; override; procedure Accept(vis: IVisitor); override; end;
  TPrinter = class(TObject, IVisitor) Out_: string; Depth: Integer; procedure VisitNum(n: Integer); procedure VisitOp(c: Char; l, r: TObject); end;
  TEval = class(TObject, IVisitor) private FSt: array of Integer; public procedure VisitNum(n: Integer); procedure VisitOp(c: Char; l, r: TObject); function Res: Integer; end;
  TIntMap = specialize TFPGMap<string, Integer>; TNodeList = specialize TFPGObjectList<TNode>;
constructor TNum.Create(x: Integer); begin V := x; end; procedure TNum.Accept(vis: IVisitor); begin vis.VisitNum(V); end;
constructor TOpNode.Create(ac: Char; al, ar: TNode); begin C := ac; L := al; R := ar; end; destructor TOpNode.Destroy; begin L.Free; R.Free; inherited Destroy; end;
procedure TOpNode.Accept(vis: IVisitor); begin vis.VisitOp(C, L, R); end;
procedure TPrinter.VisitNum(n: Integer); begin Out_ += IntToStr(n); end;
procedure TPrinter.VisitOp(c: Char; l, r: TObject); begin Inc(Depth); Out_ += '('; (l as TNode).Accept(Self); Out_ += c; (r as TNode).Accept(Self); Out_ += ')'; Dec(Depth); end;
procedure TEval.VisitNum(n: Integer); begin SetLength(FSt, Length(FSt) + 1); FSt[High(FSt)] := n; end;
procedure TEval.VisitOp(c: Char; l, r: TObject); var a, b: Integer; begin TNode(l).Accept(Self); TNode(r).Accept(Self); b := FSt[High(FSt)]; a := FSt[High(FSt) - 1]; SetLength(FSt, Length(FSt) - 2); case c of '+': VisitNum(a + b); '*': VisitNum(a * b); '-': VisitNum(a - b); end; end;
function TEval.Res: Integer; begin Result := FSt[0]; end;
var t: TNode; p: TPrinter; e: TEval; m: TIntMap; i: Integer; nl: TNodeList;
begin
  t := TOpNode.Create('+', TNum.Create(2), TOpNode.Create('*', TNum.Create(3), TOpNode.Create('-', TNum.Create(9), TNum.Create(4)))); p := TPrinter.Create; e := TEval.Create; t.Accept(p); t.Accept(e); WriteLn(p.Out_, '=', e.Res, ' ', p.Depth); p.Free; e.Free;
  m := TIntMap.Create; m.Sorted := True; m['z'] := 1; m['a'] := 2; m.Add('m', 3); m['a'] := m['a'] + 10; for i := 0 to m.Count - 1 do Write(m.Keys[i], '=', m.Data[i], ' '); WriteLn(m.IndexOf('m'), m.IndexOf('q')); m.Free;
  nl := TNodeList.Create(True); nl.Add(t); nl.Add(TNum.Create(5)); WriteLn(nl.Count, ' ', nl[1].ClassName, ' ', nl.IndexOf(t)); nl.Free;
end.
