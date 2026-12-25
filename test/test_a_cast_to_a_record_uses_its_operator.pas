{ TRec(x) with operator Explicit or :=. }
{$mode objfpc}{$H+}{$modeswitch advancedrecords}
type TQ = record lo, hi: LongInt; end; TI = record v: Integer; class operator := (i: Integer): TI; class operator Explicit(const s: string): TI; end; TW = record a, b: LongInt; end;
class operator TI.:= (i: Integer): TI; begin Result.v := i + 100; end; class operator TI.Explicit(const s: string): TI; begin Result.v := Length(s); end;
procedure P(const t: TI); begin WriteLn(t.v); end;
var q: Int64; r: TQ; t: TI; w: TW; b: Byte;
begin q := Int64(5) shl 32 + 7; r := TQ(q); WriteLn(r.lo, r.hi, TQ(q).hi); w := TW(r); WriteLn(w.a, w.b, TW(r).b); t := TI(3); WriteLn(t.v, TI(4).v); P(TI(5)); P(TI('abcd')); b := 9; P(TI(b)); P(TI(t)); end.
