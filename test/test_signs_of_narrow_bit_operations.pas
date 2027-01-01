program test_signs_of_narrow_bit_operations; {$mode objfpc}
var kase: Integer; var q, r: QWord; n, m: Int64; l: LongWord; i: Integer; w, v: Word; b: Byte; procedure p(x: Boolean); begin write(ord(x), ' '); end;
procedure main;
begin q := QWord(-5); n := 5; l := 4; i := 3; r := 1000; m := -7; w := 60000; v := 255; b := 17;
  case kase of 0: begin p(q > n); p(n < q); p(q >= n); p(q < n); p(n > q); p(q > i); p(q > n + 1); p(n + 1 < q); p(q > l); if q > n then write('T ') else write('F '); if n < q then write('T ') else write('F '); while q > n do begin write('L '); q := 0; end; writeln; end;
1: writeln(r div m, ' ', r mod m, ' ', r div i, ' ', r mod i, ' ', q div l, ' ', q mod l, ' ', m div l, ' ', n div m, ' ', q div n, ' ', r div w);
2: begin p((w and v) > m); p((w or v) > i); p((w xor v) > m); p((l and $f0) >= m); p((b or 1) > m); p((w or v) - 60001 > 0); p((b and 1) - 2 < 0); p((b or 32) * -1 < 0); writeln(i * (w or v) * -1, ' ', (b xor v) - 255, ' ', not (w or v), ' ', (l or w) + l, ' ', (l or $80000000) * 2, ' ', (l or $80000000) + (l or $80000000), ' ', -(b or 1)); end;
3: begin i := -100; while i + (b and 15) * 7 < 0 do i := i + (b and 15) * 3; writeln(i); i := 5; i := i - (w shr 8); writeln(i, ' ', i div (b shr 2), ' ', i mod (b and 7 + 2), ' ', (i * (b or 2)) div 4, ' ', abs(i * (w shr 4)), ' ', i / (b shr 1):0:3, ' ', (b shr 1) / i:0:3); end; end;
end;
begin
  for kase := 0 to 3 do main;
end.
