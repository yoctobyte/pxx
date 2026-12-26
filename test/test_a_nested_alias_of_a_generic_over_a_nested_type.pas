{ The alias and the plain use are one type, per instance. }
{$mode delphi}{$H+}
type IC<T> = interface function Cmp(const a, b: T): Integer; end; TD<T> = class(TInterfacedObject, IC<T>) function Cmp(const a, b: T): Integer; end; TL<T> = class F: T; function G(const x: T): Integer; end;
 TBus<T> = class public type TSub = record V: T; Tag: Integer; end; TSubs = TL<TSub>; public A: TSubs; B: TL<TSub>; end;
function TD<T>.Cmp(const a, b: T): Integer; begin Result := SizeOf(T); end;
function TL<T>.G(const x: T): Integer; var c: IC<T>; begin c := TD<T>.Create; Result := c.Cmp(x, F); end;
var b: TBus<string>; c: TBus<Integer>; begin b := TBus<string>.Create; c := TBus<Integer>.Create; b.A := TBus<string>.TSubs.Create; WriteLn(b.A.G(b.A.F)); end.
