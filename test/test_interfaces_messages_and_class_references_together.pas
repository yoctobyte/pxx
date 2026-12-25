{ implements, message methods, class constructors, virtual class methods, nested classes. }
program b1;
{$mode objfpc}{$H+}
uses SysUtils;
type
 IGreet = interface ['{A1111111-2222-3333-4444-555555555555}'] function Hi: string; procedure SetN(const v: string); property N: string write SetN; end;
 TG = class(TInterfacedObject, IGreet) FN: string; function Hi: string; procedure SetN(const v: string); end;
 THost = class(TInterfacedObject, IGreet) private FG: IGreet; public constructor Create; property G: IGreet read FG implements IGreet; end;
 TMsg = record Id: Cardinal; P: Integer; end;
 TA = class procedure H1(var m: TMsg); message 5; procedure H2(var m: TMsg); message 6; procedure DefaultHandler(var m); override; function V: Integer; virtual; class function CV: string; virtual; class constructor CInit; end;
 TBB = class(TA) procedure H1(var m: TMsg); message 5; function V: Integer; override; class function CV: string; override; end;
 TCC = class(TBB) function V: Integer; reintroduce; end;
 TAC = class of TA;
 TOuter = class type TInner = class private FO: TOuter; public function Get: Integer; end; private FV: Integer; public I: TInner; constructor Create; destructor Destroy; override; end;
function TG.Hi: string; begin Result := 'hi ' + FN; end;
procedure TG.SetN(const v: string); begin FN := v; end;
constructor THost.Create; begin FG := TG.Create; end;
procedure TA.H1(var m: TMsg); begin WriteLn('A.H1 ', m.P); end;
procedure TA.H2(var m: TMsg); begin WriteLn('A.H2 ', m.P); m.P := m.P + 1; end;
procedure TA.DefaultHandler(var m); begin WriteLn('def ', TMsg(m).Id); end;
function TA.V: Integer; begin Result := 1; end;
class function TA.CV: string; begin Result := 'ca ' + ClassName; end;
class constructor TA.CInit; begin WriteLn('cinit'); end;
procedure TBB.H1(var m: TMsg); begin WriteLn('B.H1'); inherited H1(m); end;
function TBB.V: Integer; begin Result := inherited V + 10; end;
class function TBB.CV: string; begin Result := 'cb ' + inherited CV; end;
function TCC.V: Integer; begin Result := inherited V + 100; end;
function TOuter.TInner.Get: Integer; begin Result := FO.FV; end;
constructor TOuter.Create; begin FV := 33; I := TInner.Create; I.FO := Self; end;
destructor TOuter.Destroy; begin I.Free; inherited; end;
var g: IGreet; m: TMsg; a: TA; c: TAC; o: TOuter; cc: TCC;
begin g := THost.Create; g.N := 'bob'; WriteLn(g.Hi); (g as IGreet).SetN('al'); WriteLn(g.Hi);
 a := TBB.Create; m.Id := 5; m.P := 2; a.Dispatch(m); m.Id := 6; a.Dispatch(m); WriteLn(m.P); m.Id := 9; a.Dispatch(m); WriteLn(a.V, a.CV); a.Free;
 c := TBB; WriteLn(c.CV, c.ClassName, c.ClassParent.ClassName, c.InheritsFrom(TA)); cc := TCC.Create; WriteLn(cc.V, TA(cc).V, cc.CV); cc.Free; o := TOuter.Create; WriteLn(o.I.Get); o.Free; end.
