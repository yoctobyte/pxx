{ var i: IInterface; i := TInterfacedObject.Create, with Classes used. }
{$mode objfpc}{$H+}
uses SysUtils, Classes;
type TC = class(TInterfacedObject) end; TR = record I: IInterface; U: IUnknown; end;
var a: IInterface; u: IUnknown; r: TR; o: TInterfacedObject; ar: array of IInterface;
procedure P(const x: IInterface); begin WriteLn(x <> nil); end;
begin
{1}a := TC.Create;
{2}u := TC.Create;
{3}r.I := TC.Create;
{4}r.U := TC.Create;
{5}o := TC.Create; a := o; 
{6}P(TC.Create);
{7}SetLength(ar, 1); ar[0] := TC.Create;
{8}a := TInterfacedObject.Create; r.I := a; u := a; a := u;
WriteLn('ok');
end.
