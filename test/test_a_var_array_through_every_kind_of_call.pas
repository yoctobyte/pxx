{ Virtual, class virtual, interface, constructor, class reference, method pointer. }
{$mode objfpc}
type II = interface procedure IQ(var a: array of Integer); end;
 TB = class(TInterfacedObject, II) constructor Create(var a: array of Integer); procedure V(var a: array of Integer); virtual; function VF(var a: array of Integer): Integer; virtual; class procedure CV(var a: array of Integer); virtual; procedure IQ(var a: array of Integer); procedure N(var a: array of Integer); end; TBC = class of TB;
 TG = class constructor Create(var a: array of Integer); virtual; end; TGC = class of TG;
constructor TB.Create(var a: array of Integer); begin Inc(a[0]); end; procedure TB.V(var a: array of Integer); begin Inc(a[0], 10); end; function TB.VF(var a: array of Integer): Integer; begin Inc(a[1], 10); VF := a[1] * 2; end; class procedure TB.CV(var a: array of Integer); begin Inc(a[0], 100); end; procedure TB.IQ(var a: array of Integer); begin Inc(a[0], 1000); end; procedure TB.N(var a: array of Integer); begin Inc(a[0], 10000); end; constructor TG.Create(var a: array of Integer); begin Inc(a[1], 7); end;
var x: array[0..2] of Integer = (0, 0, 0); b: TB; i: II; c: TBC; g: TGC; h: TG; m: procedure(var a: array of Integer) of object;
begin b := TB.Create(x); WriteLn(x[0]); b.V(x); WriteLn(x[0]); WriteLn(b.VF(x), x[1]); c := TB; c.CV(x); WriteLn(x[0]); b.N(x); WriteLn(x[0]); m := @b.V; m(x); WriteLn(x[0]); i := b; i.IQ(x); WriteLn(x[0]); g := TG; h := g.Create(x); WriteLn(x[1]); h.Free; h := TG.Create(x); WriteLn(x[1]); h.Free; end.
