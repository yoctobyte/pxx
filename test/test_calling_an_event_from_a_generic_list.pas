{ L[0](x) with L a TList of method pointers. }
{$mode delphi}
uses Generics.Collections;
type TEvt<T> = procedure(const x: T) of object; TE = procedure(const x: Integer) of object; TF = function(x: Integer): Integer; TR = class N: Integer; procedure OnI(const x: Integer); end; TB<T> = class type TL = TList<TEvt<T>>; var L: TL; A: array of TEvt<T>; E: TEvt<T>; procedure Go(const x: T); end;
procedure TR.OnI(const x: Integer); begin Inc(N, x); end; function Dbl(x: Integer): Integer; begin Result := 2 * x; end;
procedure TB<T>.Go(const x: T); var h: TEvt<T>; i: Integer; begin h := L[0]; h(x); for i := 0 to L.Count - 1 do L[i](x); E := L[0]; E(x); SetLength(A, 1); A[0] := h; A[0](x); L.Items[0](x); end;
var r: TR; L: TList<TE>; h: TE; b: TB<Integer>; f: TList<TF>; e: TEvt<Integer>;
begin r := TR.Create; L := TList<TE>.Create; L.Add(r.OnI); h := L[0]; h(1); WriteLn(r.N); L[0](10); WriteLn(r.N); L.Items[0](100); WriteLn(r.N); L.First()(1000); WriteLn(r.N); f := TList<TF>.Create; f.Add(Dbl); WriteLn(f[0](4)); r.N := 0; e := r.OnI; e(3); WriteLn(r.N); b := TB<Integer>.Create; b.L := TB<Integer>.TL.Create; b.L.Add(r.OnI); b.Go(1); WriteLn(r.N); end.
