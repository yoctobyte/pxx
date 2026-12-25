{ v := Double(i) with a user-defined conversion. }
{$mode objfpc}{$H+}{$modeswitch advancedrecords}
uses SysUtils;
type TRow = array[0..2] of LongInt; TS = array[1..2] of string; TB = packed array[0..3] of Byte; TPt = record X, Y: Integer; N: string; end; TPts = array[0..1] of TPt; TD = array[0..1] of Double;
 TC = class D: array of TRow; function Row(i: Integer): TRow; function VR: TS; virtual; class function CS(const p: string): TS; end; TR = record function B: TB; end; TFn = function: TS;
procedure P(const a: array of LongInt); var i: Integer; begin Write(Length(a), ':'); for i := 0 to High(a) do Write(a[i], ' '); WriteLn; end;
procedure Q(a: array of string); var i: Integer; begin Write(Length(a), ':'); for i := 0 to High(a) do begin a[i] := a[i] + '!'; Write(a[i], ' '); end; WriteLn; end;
function J(const a: array of string; const sep: string): string; var i: Integer; begin Result := ''; for i := 0 to High(a) do Result := Result + a[i] + sep; end;
procedure H(const a: array of Byte); var b: Byte; begin for b in a do Write(IntToHex(b, 2)); WriteLn; end;
procedure T(const a: array of TPt); var i: Integer; begin for i := Low(a) to High(a) do Write(a[i].X, a[i].Y, a[i].N, ' '); WriteLn; end;
function S(const a: array of Double): Double; var d: Double; begin Result := 0; for d in a do Result := Result + d; end;
function TC.Row(i: Integer): TRow; begin Result := D[i]; end; function TC.VR: TS; begin Result[1] := 'v' + IntToStr(Length(D)); Result[2] := 'r'; end; class function TC.CS(const p: string): TS; begin Result[1] := p + '1'; Result[2] := p + '2'; end;
function TR.B: TB; begin Result[0] := 10; Result[1] := 255; Result[2] := 0; Result[3] := 1; end;
function Pts(k: Integer): TPts; begin Result[0].X := k; Result[0].Y := 2; Result[0].N := 'p' + IntToStr(k); Result[1] := Result[0]; Result[1].N := Result[1].N + 'q'; end; function DD: TD; begin Result[0] := 1.5; Result[1] := 2; end; function GS: TS; begin Result[1] := 'g'; Result[2] := IntToStr(7); end;
var c: TC; r: TR; i: Integer; f: TFn;
begin c := TC.Create; SetLength(c.D, 2); c.D[1][1] := 4; P(c.Row(1)); f := @GS; for i := 1 to 3 do begin Q(c.VR); Q(TC.CS(IntToStr(i))); WriteLn(J(TC.CS('x' + IntToStr(i)), ','), J(c.VR, '-')); T(Pts(i)); end; H(r.B); WriteLn(S(DD):0:2, J(GS, ''), J(f(), '')); c.Free; end.
