{$mode objfpc}{$H+}{$M+}
{ every road by which only DATA reaches a method: the per-class dead-code pass
  must keep these, and drop those of TNever }
uses SysUtils;
type
  TBase = class procedure Hi; virtual; class function Nm: string; virtual; destructor Destroy; override; end;
  TBaseClass = class of TBase;
  TOne = class(TBase) procedure Hi; override; class function Nm: string; override; end;
  TTwo = class(TOne) procedure Hi; override; destructor Destroy; override; end;
  TThree = class(TBase) class function Nm: string; override; end;
  IDo = interface ['{11111111-2222-3333-4444-555555555555}'] procedure Go(n: Integer); end;
  TImpl = class(TInterfacedObject, IDo) procedure Go(n: Integer); virtual; destructor Destroy; override; end;
  TImpl2 = class(TImpl) procedure Go(n: Integer); override; end;
  TPub = class published procedure Named; end;
  TOuter = class f: TBase; function Make(k: TBaseClass): TBase; end;
  TNever = class procedure Hi; virtual; procedure MarkerNeverCalled; virtual; end;
  EMine = class(Exception) function ToString: string; override; end;
const Tbl: array[0..1] of TBaseClass = (TOne, TThree);
procedure TBase.Hi; begin WriteLn('base'); end;
class function TBase.Nm: string; begin Result := 'nbase'; end;
destructor TBase.Destroy; begin WriteLn('~', ClassName); inherited; end;
procedure TOne.Hi; begin WriteLn('one'); end;
class function TOne.Nm: string; begin Result := 'none'; end;
procedure TTwo.Hi; begin inherited Hi; WriteLn('two'); end;
destructor TTwo.Destroy; begin WriteLn('two dies'); inherited; end;
class function TThree.Nm: string; begin Result := 'nthree'; end;
procedure TImpl.Go(n: Integer); begin WriteLn('go', n); end;
destructor TImpl.Destroy; begin WriteLn('impl dies'); inherited; end;
procedure TImpl2.Go(n: Integer); begin inherited Go(n + 1); WriteLn('go2'); end;
procedure TPub.Named; begin WriteLn('named'); end;
function TOuter.Make(k: TBaseClass): TBase; begin Result := k.Create; end;
procedure TNever.Hi; begin MarkerNeverCalled; end;
procedure TNever.MarkerNeverCalled; begin WriteLn('never'); end;
function EMine.ToString: string; begin Result := 'mine:' + Message; end;
type TProc = procedure of object;
var b: TBase; i: Integer; d: IDo; m: TMethod; p: TPub; o: TOuter; k: TBaseClass; n: TObject;
begin
  for i := 0 to 1 do begin k := Tbl[i]; b := k.Create; b.Hi; WriteLn(b.Nm, k.Nm); b.Free; end;
  o := TOuter.Create; b := o.Make(TTwo); b.Hi; b.Free; o.Free;
  d := TImpl2.Create; d.Go(3); d := nil;
  p := TPub.Create; m.Code := p.MethodAddress('Named'); m.Data := p; TProc(m)(); p.Free;
  n := TTwo.Create; if n is TOne then (n as TBase).Hi; n.Free;
  try raise EMine.Create('x'); except on e: Exception do WriteLn(e.ToString, e.ClassName); end;
  try i := 0; i := 5 div i; except on e: EDivByZero do WriteLn('div'); end;
end.
