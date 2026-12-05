{ PChar(a) where a is a fixed ARRAY OF CHAR -- a typed constant (FPC
  fpchash.pas:146, `pChar(Base64Chars)`), a global and a local variable, and
  a record field: the address of the first element, as fpc gives it. fpc takes
  only a ZERO-BASED array this way (`array[1..6] of char` is "Illegal type
  conversion"), and a lone Char variable is refused too. Output is fpc 3.2.2's. }
program pchar_of_a_char_array;
{$mode objfpc}
const
  Digits: array[0..9] of char = '0123456789';
type
  TRec = record tag: longint; name: array[0..7] of char; end;
var
  g: array[0..5] of char;
  r: TRec;
  p: PChar;

procedure Local;
var a: array[0..4] of char; q: PChar;
begin
  a[0] := 'x'; a[1] := 'y'; a[2] := 'z'; a[3] := #0; a[4] := '?';
  q := PChar(a);
  writeln(q, ' ', q[1], ' ', q = @a[0]);
end;

begin
  p := PChar(Digits);
  writeln(p[3], p[9], ' ', p = @Digits[0]);
  g[0] := 'h'; g[1] := 'e'; g[2] := 'y'; g[3] := #0;
  p := PChar(g);
  writeln(p, ' ', Length(AnsiString(p)));
  r.name[0] := 'o'; r.name[1] := 'k'; r.name[2] := #0;
  writeln(PChar(r.name), ' ', PChar(r.name) = @r.name[0]);
  Local;
end.
