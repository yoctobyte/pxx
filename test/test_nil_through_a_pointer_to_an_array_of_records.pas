{ Only the handle is cleared, and the array is released. }
{$mode objfpc}{$H+}
type TRc = record a, b: string; k: Int64; end; TDR = array of TRc; IA = interface ['{11111111-2222-3333-4444-555555555555}'] function N: Integer; end; TA = class(TInterfacedObject, IA) v: Integer; constructor Create(x: Integer); destructor Destroy; override; function N: Integer; end; TDI = array of IA; TM = procedure of object; TDM = array of TM; TDD = array of TDR; TH = record z: Integer; d: TDR; e: Integer; end; PTH = ^TH;
constructor TA.Create(x: Integer); begin v := x; end; destructor TA.Destroy; begin Write('~', v, ' '); inherited; end; function TA.N: Integer; begin N := v; end;
var a: array[0..2] of TDR; pr: ^TDR; i1: array[0..2] of TDI; pi, qi: ^TDI; m: array[0..2] of TDM; pm: ^TDM; dd: TDD; pd: ^TDD; h: TH; ph: PTH; k: Integer;
procedure Show; begin for k := 0 to 2 do Write(Length(a[k]), Length(i1[k]), Length(m[k]), ' '); WriteLn; end;
begin for k := 0 to 2 do begin SetLength(a[k], k + 1); a[k][0].a := 'r'; a[k][0].a := a[k][0].a + 's'; SetLength(i1[k], k + 1); i1[k][0] := TA.Create(k); SetLength(m[k], k + 1); end; Show;
 pr := @a[0]; pr^ := nil; pi := @i1[0]; pi^ := nil; pm := @m[0]; pm^ := nil; Show; pr := @a[1]; pr^ := a[2]; pi := @i1[1]; qi := @i1[2]; pi^ := qi^; Show; WriteLn(pi^[0].N, pr^[0].a); qi^ := nil; WriteLn(pi^[0].N); pr^ := Default(TDR); Show;
 SetLength(dd, 2); SetLength(dd[1], 2); dd[1][1].k := 5; dd[0] := dd[1]; dd[1] := nil; pd := @dd; WriteLn(Length(dd[0]), Length(dd[1]), dd[0][1].k); pd^[0] := nil; WriteLn(Length(pd^[0]), Length(dd)); pd^ := nil; WriteLn(Length(dd));
 h.z := 1; h.e := 2; SetLength(h.d, 2); ph := @h; ph^.d := nil; WriteLn(h.z, h.e, Length(h.d)); SetLength(h.d, 2); ph^.d := Default(TDR); WriteLn(h.z, h.e, Length(h.d)); pi^ := nil; WriteLn('end'); end.
