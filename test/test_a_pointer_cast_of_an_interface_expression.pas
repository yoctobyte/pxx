{ as, calls, Supports }
{$mode objfpc}{$H+}
uses SysUtils;
type IShape = interface ['{0A0B0C0D-0000-0000-0000-000000000001}'] function Area: Double; function Me: IShape; end;
  TSq = class(TInterfacedObject, IShape) S: Double; constructor Create(x: Double); destructor Destroy; override; function Area: Double; function Me: IShape; class function Mk(x: Double): IShape; virtual; end;
  TSqClass = class of TSq; TF = function: IShape;
constructor TSq.Create(x: Double); begin S := x; end; destructor TSq.Destroy; begin inherited; end;
function TSq.Area: Double; begin Result := S * S; end; function TSq.Me: IShape; begin Result := Self; end; class function TSq.Mk(x: Double): IShape; begin Result := Self.Create(x); end;
var g: IShape; function Get: IShape; begin Result := g; end;
procedure Same(const w: string; p: Pointer); begin WriteLn(w, p = Pointer(g)); end;
procedure Go;
var p: Pointer; c: TSqClass; f: TF; t: IShape; i: Integer; u: PtrUInt;
begin
  p := Pointer(g as IShape); Same('as ', p); Same('call ', Pointer(Get)); f := @Get; Same('ind ', Pointer(f())); Same('intf ', Pointer(g.Me)); Same('arg ', g as IShape); Same('arg2 ', Get); Same('arg3 ', g.Me);
  u := PtrUInt(g.Me); WriteLn(u = PtrUInt(Pointer(g))); c := TSq; t := c.Mk(3); WriteLn(t.Area:0:0); t := nil;
  for i := 1 to 2 do if Supports(g as IInterface, IShape, t) then WriteLn(t.Area:0:0); t := nil; if Supports(Get, IShape, t) then WriteLn(t.Area:0:0); if Supports(c.Mk(7), IShape, t) then WriteLn(t.Area:0:0);
end;
begin g := TSq.Create(5); Go; WriteLn('end'); g := nil; end.
