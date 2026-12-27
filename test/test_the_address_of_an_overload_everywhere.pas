{ fields, constants, methods }
{$mode objfpc}{$H+}
type TI = procedure(a: LongInt); TS = procedure(a: string); TMI = procedure(a: LongInt) of object; TMS = procedure(const a: string) of object; TFI = function(a: LongInt): LongInt;
  TC = class FE: TMS; procedure M(a: LongInt); overload; procedure M(const a: string); overload; virtual; procedure Go; property E: TMS read FE write FE; end;
  TD = class(TC) procedure M(const a: string); override; end;
  TR = record i: TI; s: TS; end;
procedure F(a: string); overload; begin WriteLn('S ', a); end;
procedure F(a: LongInt); overload; begin WriteLn('I ', a); end;
procedure F(a, b: LongInt); overload; begin WriteLn('II ', a, b); end;
function G(a: Double): LongInt; overload; begin Result := 1; end;
function G(a: LongInt): LongInt; overload; begin Result := a + 1; end;
procedure TC.M(a: LongInt); begin WriteLn('MI ', a); end; procedure TC.M(const a: string); begin WriteLn('MS ', a); end;
procedure TD.M(const a: string); begin WriteLn('DS ', a); end;
procedure RunS(p: TS); begin p('run'); end; procedure RunM(p: TMS); begin p('runm'); end;
procedure TC.Go; var p: TMI; q: TMS; begin p := @M; p(5); q := @M; q('go'); end;
const CI: TI = @F; CS: TS = @F; CA: array[0..1] of TI = (@F, @F); CR: TR = (i: @F; s: @F);
var p: TI; q: TS; r: TR; a: array[0..1] of TS; c: TC; m: TMS; g1: TFI; vi: TI = @F;
begin p := @F; p(3); q := @F; q('x'); r.i := @F; r.s := @F; r.i(4); r.s('r'); a[1] := @F; a[1]('arr'); RunS(@F); CI(1); CS('cs'); CA[1](8); CR.i(6); CR.s('cr'); g1 := @G; WriteLn(g1(4)); vi(12);
 c := TD.Create; m := @c.M; m('d'); c.Go; c.Free; end.
