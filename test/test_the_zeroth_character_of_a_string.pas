{ Old code: s[0] of a string is its length byte. }
var dummy: Byte; s: string; i: Integer; c: Char; n: Byte; a: array[0..1] of string; r: record S: string; end;
procedure P(var x: string); begin x[0] := Chr(3); end; function F(k: Integer): string; var i: Integer; begin F[0] := Chr(k); for i := 1 to k do F[i] := Chr(64 + i); end;
begin
  s := 'hello'; WriteLn(Ord(s[0])); s[0] := #2; WriteLn(s, Length(s)); s := 'abcdef'; s[0] := Chr(4); WriteLn(s); n := 1; s[0] := Char(n); WriteLn('[', s, ']'); s := ''; for i := 1 to 5 do begin s := s + '-----'; end; Dec(s[0], 3); WriteLn(Length(s), Length(s) = Byte(s[0])); c := s[0]; WriteLn(Ord(c)); if s[0] = #22 then WriteLn('eq'); a[1] := 'xyzw'; P(a[1]); WriteLn(a[1]); r.S := 'qwerty'; r.S[0] := #3; WriteLn(r.S, Ord(r.S[0])); WriteLn(F(4));
  s[0] := #0; WriteLn(s = ''); for i := 1 to Ord(a[1][0]) do Write(a[1][i], '.'); WriteLn; Inc(a[1][0]); WriteLn(Length(a[1]));
end.
