{$mode objfpc}{$H+}
program test_string_append_to_any_destination;
{ 60000 appends to each kind of destination: a copy of the whole string per
  append made this run for minutes }
type R = record s: string; end;
     T = class f: string; procedure A(const x: string); function B(n: Integer): string; end;
var r1: R; o: T; a: array[0..1] of string; k, i: Integer; p: ^string; g: string;
function Num(i: Integer): string; var s: string; begin Str(i, s); Num := s; end;
procedure App(var d: string; const s: string); begin d := d + s; end;
procedure T.A(const x: string); begin f := f + x; end;
function T.B(n: Integer): string; var i: Integer; begin B := ''; for i := 1 to n do B := B + Num(i) + ','; end;
function Sum(const s: string): LongWord; var i: Integer; c: LongWord; begin c := 0; for i := 1 to Length(s) do c := (c * 31 + Ord(s[i])) and $FFFFFF; Sum := c; end;
begin
  o := T.Create; p := @a[1];
  for k := 0 to 6 do
    for i := 1 to 60000 do
      case k of
        0: r1.s := r1.s + 'eighteen characters';
        1: o.A('eighteen characters');
        2: a[0] := a[0] + 'eighteen' + Num(i);
        3: p^ := p^ + 'eighteen characters';
        4: App(g, 'eighteen characters');
        5: g := g + ', ' + 'x';
        6: r1.s := r1.s + 'y' + Num(i) + #10;
      end;
  WriteLn(Length(r1.s), ' ', Sum(r1.s), ' ', Length(o.f), ' ', Length(a[0]), ' ', Sum(a[0]), ' ', Length(a[1]), ' ', Length(g), ' ', Sum(g), ' ', Sum(o.B(60000)));
end.
