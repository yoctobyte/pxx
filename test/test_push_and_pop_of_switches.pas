{ the push and pop directives }
{$mode objfpc}{$H+}
uses SysUtils;
type TE1 = (a1, a2);
{$push}{$packrecords 1}{$packenum 1}{$H-}{$R+}{$scopedenums on}
type TP = record b: Byte; i: Integer; end; TE2 = (b1, b2); TS = record s: string; end;
{$pop}
type TN = record b: Byte; i: Integer; end; TE3 = (c1, c2); TT = record s: string; end;
{$PUSH}{$A2} type TQ = record b: Byte; i: Integer; end; {$push}{$A8} type TQ2 = record b: Byte; i: Int64; end; {$pop} type TQ3 = record b: Byte; i: Int64; end; {$pop} type TQ4 = record b: Byte; i: Int64; end;
{$push}{$Q+}{$R+}{$I-} procedure K; var x: Byte; begin x := 200; try x := x + 100; WriteLn(x); except on e: Exception do WriteLn(e.ClassName); end; end; {$pop}
procedure M; var x: Byte; f: Text; begin x := 200; try x := x + 100; WriteLn(x); except on e: Exception do WriteLn(e.ClassName); end; Assign(f, '/nonexist/z'); try Reset(f); WriteLn('no'); except on e: EInOutError do WriteLn('io'); end; end;
{$pointermath on}{$assertions on}{$push}{$assertions off} procedure Z; begin Assert(False, 'x'); WriteLn('z'); end; {$pop} procedure Z2; begin try Assert(False, 'y'); WriteLn('z2'); except on e: EAssertionFailed do WriteLn('assert'); end; end;
begin WriteLn(SizeOf(TP), SizeOf(TE2), SizeOf(TS), ' ', SizeOf(TN), SizeOf(TE3), ' ', SizeOf(TT)); WriteLn(SizeOf(TQ), ' ', SizeOf(TQ2), ' ', SizeOf(TQ3), ' ', SizeOf(TQ4)); K; M; WriteLn(Ord(c2)); Z; Z2; end.
