{$mode objfpc}{$H+}
unit generictreebase;
interface
type THid = record A: Integer; B: string; end; TK = (ka, kb);
const HidC = 40;
function Hid(x: Integer): Integer;
type generic TV<T> = class F: T; procedure Go(const x: T); function Mk(const x: T): Integer; end;
generic function GF<T>(const x: T): string;
implementation
function Hid(x: Integer): Integer; begin Result := x + HidC; end;
procedure TV.Go(const x: T);
const cN = 3; cS: array[0..1] of Integer = (40, 2); cT = 'txt';
type TL = array of T;
var h: THid; l: TL; k: TK; i: Integer; y: T;
  function Inner(n: Integer): Integer; const cI = 5; begin Result := n + cI + cN + Length(l); end;
begin y := x; h.A := Hid(1); h.B := cT; SetLength(l, cN); for i := 0 to cN - 1 do l[i] := y; k := kb; F := l[2]; WriteLn(h.A, h.B, Length(l), Ord(k), cS[0], cS[1], Inner(1)); end;
function TV.Mk(const x: T): Integer; const c = 2; begin F := x; Result := c * SizeOf(T); end;
generic function GF<T>(const x: T): string; const cQ = 'q'; var t2: T; begin t2 := x; if SizeOf(t2) > 0 then Result := cQ; end;
end.
