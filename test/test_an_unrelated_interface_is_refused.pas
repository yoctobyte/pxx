{ one interface is no other }
{$mode objfpc}
type IA = interface procedure A; end; IB = interface procedure B; end; IC = interface(IA) procedure C; end;
TX = class(TInterfacedObject, IA, IB, IC) procedure A; procedure B; procedure C; end;
procedure TX.A; begin end; procedure TX.B; begin end; procedure TX.C; begin end;
var a: IA; b: IB; c: IC; u: IInterface; k: IUnknown;
begin a := TX.Create; u := a; k := u; u := k; c := TX.Create; a := c; b := a; end.
