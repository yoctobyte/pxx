program test_casts_of_records_to_sets; {$mode objfpc}
var kase: Integer;
type TS = set of 0..31; TW = record x, y: SmallInt; end; T1 = packed record b: LongWord; end; TB = set of 0..31; T8 = record a, b: LongInt; end;
function m4: TW; begin result.x := 5; result.y := 0; end; function m1: T1; begin result.b := 6; end;
function m8: T8; begin result.a := 1; result.b := 4; end;
var k: Integer; w: TW; s: TS; b: TB;

procedure main;
begin case kase of 0: begin s := TS(w); for k in s do write(k); end; 1: begin s := TS(m4); for k in s do write(k); end; 2: write(2 in TS(w), 1 in TS(w)); 3: write(2 in TS(m4), 1 in TS(m4)); 4: begin b := TB(m1); for k in b do write(k); end; 5: write(2 in TB(m1), 0 in TB(m1)); end; writeln;
end;
begin w := m4;
  for kase := 0 to 5 do main;
end.
