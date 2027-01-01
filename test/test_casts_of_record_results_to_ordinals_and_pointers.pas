program test_casts_of_record_results_to_ordinals_and_pointers; {$mode objfpc}{$packenum 1}
var kase: Integer;
type TE = (a, b, c); TS = set of 0..31; TW = record x, y: SmallInt; end; T1 = packed record b: Byte; end; T2 = packed record w: Word; end; T8 = record p, q: LongInt; end; TP = record p: Pointer; end; TO_ = class n: Integer; end;
function m1: T1; begin result.b := 1; end; function m4: TW; begin result.x := 5; result.y := 0; end; function m2: T2; begin result.w := 66; end; function m8: T8; begin result.p := 1; result.q := 2; end; var o: TO_; function mp: TP; begin result.p := o; end;
var k: Integer; w: TW; t: TE; s: TS;
procedure main;
begin case kase of 0: write(ord(TE(m1))); 1: begin s := TS(m4); for k in s do write(k); end; 2: write(WideChar(m2) = 'B'); 3: write(Boolean(m1)); 4: write(Pointer(mp) = pointer(o)); 5: write(TO_(mp).n); 6: write(QWord(m8)); 7: write(Word(m2)); 8: write(SmallInt(m2) + 1); 9: write(ShortInt(m1)); 10: write(Cardinal(m4)); 11: write(PtrUInt(mp) = ptruint(o)); 12: write(PInteger(mp) = pointer(o)); 13: write(Int64(m8) shr 32); 14: begin k := LongInt(m4) * 2; write(k); if LongInt(m4) = 5 then write('y'); end; end; writeln;
end;
begin o := TO_.Create; o.n := 9; w := m4;
  for kase := 0 to 14 do main;
end.
