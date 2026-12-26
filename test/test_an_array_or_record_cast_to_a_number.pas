{ The bytes of the array, not its address. }
{$mode objfpc}{$H+}
type TR4 = packed record a, b: Word; end; TR8 = record x, y: LongInt; end; TW = array[0..1] of Word; TB8 = array[0..7] of Byte; TH = record w: TW; r: TR4; end; TCol = (cA, cB); TE = array[0..3] of Char; TB1 = array[0..0] of Byte; TS = set of 0..31;
const kw: TW = (3, 4); var w: TW; r: TR4; r8: TR8; b: TB8; h: TH; p: ^TW; e: TE; aw: array[0..1] of TW; k: Int64; d: Double; s: Single; b2: array[0..1] of Byte; z: record q: Pointer; end;
function F(const v: TW): LongInt; begin F := LongInt(v); end; function G(v: TR4): Cardinal; begin G := Cardinal(v); end;
begin w[0] := 1; w[1] := 2; r.a := 3; r.b := 4; r8.x := 5; r8.y := 6; d := 1.5; Move(d, b, 8); h.w := w; h.r := r; p := @w; e := 'ABCD'; aw[1] := w; b2[0] := 7; b2[1] := 1; z.q := @w;
 WriteLn(LongInt(w), ' ', Cardinal(w), ' ', LongInt(r), ' ', Int64(r8), ' ', Int64(b)); k := LongInt(w); WriteLn(k); WriteLn(LongInt(h.w), ' ', LongInt(h.r), ' ', LongInt(p^), ' ', LongInt(aw[1]), ' ', LongInt(e), ' ', Word(b2), ' ', SmallInt(b2)); WriteLn(F(w), ' ', G(r), ' ', LongInt(kw)); WriteLn(Double(b):0:2, ' ', LongInt(w) = 131073, ' ', LongInt(w) + 1, ' ', QWord(b) shr 52); if Pointer(z) = @w then WriteLn('ptr'); r := TR4(w); WriteLn(r.a, r.b); end.
