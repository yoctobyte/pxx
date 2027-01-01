{ {$Q+} on 64-bit sums, signed and unsigned, on every target }
{$Q+}
program test_q_overflow_64;
uses sysutils;
var a, b: Int64; c, d: Integer; u, v: QWord; n: Integer;
procedure T(k: Integer);
begin
  a := High(Int64); b := 1; c := High(Integer); d := 1; u := High(QWord); v := 5;
  try
    case k of
      1: a := a + b;
      2: begin a := -a; a := a - b; end;
      3: a := a - b;
      4: begin a := -a; b := 2; a := a - b; end;
      5: a := a + Int64(0);
      6: u := u + v;
      7: u := v - u;
      8: begin u := u - v; u := u + v; end;
      9: begin a := Low(Int64); a := a + a; end;
      10: begin a := 0; b := Low(Int64); a := a - b; end;
      11: begin a := -1; b := Low(Int64); a := a - b; end;
      12: begin a := 4294967295; b := 1; a := a + b; a := a - b; end;
      13: a := a * 2;
      14: u := u * 2;
      15: begin u := v - v; u := 4294967296; u := u - 1; u := u + 1; end;
    end;
    writeln(k, ' ', a, ' ', c, ' ', u);
  except
    on E: EIntOverflow do writeln(k, ' overflow');
  end;
end;
begin
  for n := 1 to 15 do T(n);
end.
