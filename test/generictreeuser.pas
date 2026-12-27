{$mode objfpc}{$H+}
unit generictreeuser;
interface
uses generictreebase;
type TI = specialize TV<Integer>;
procedure Run;
implementation
type TPriv = record Q: string; N: Integer; end; TP = specialize TV<TPriv>; TH = class Z: Integer; end; TO1 = specialize TV<TH>;
const cN = 77; HidC = 1000;
function Hid(x: Integer): Integer; begin Result := -x; end;
procedure Run; var i: TI; p: TP; r: TPriv; o: TO1;
begin i := TI.Create; i.Go(6); WriteLn(i.F, i.Mk(9)); i.Free; p := TP.Create; r.Q := 'qq'; r.N := 5; p.Go(r); WriteLn(p.F.Q, p.F.N); p.Free; o := TO1.Create; o.Go(nil); WriteLn(o.F = nil); o.Free; WriteLn(specialize GF<Integer>(4), specialize GF<TPriv>(r), cN, Hid(1), HidC); end;
end.
