program test_fixed_arrays_of_char_arrays; {$mode objfpc}{$H+}
{ A fixed array of `array of Char` in a field or behind a pointer was copied as
  if it were text. }
type T1 = array of Char; D2 = array of T1; F0 = array[0..1] of D2; HF0 = record x: Byte; y: F0; end; G1 = array[0..1] of T1; HG = record x: Byte; y: G1; end; PF = ^F0;
procedure p1; var h: HF0; b: F0; begin setlength(b[1], 2, 2); b[1][1][1] := 'q'; h.y := b; writeln(h.y[1][1][1], length(b[1])); end;
procedure p2; var h: HF0; b: F0; begin setlength(h.y[1], 2, 2); h.y[1][1][1] := 'q'; b := h.y; writeln(h.y[1][1][1], length(b[1])); end;
procedure p3; var h: HG; b: G1; begin setlength(b[1], 2); b[1][1] := 'q'; h.y := b; writeln(h.y[1][1], length(b[1])); end;
procedure p4; var h: PF; b: F0; begin new(h); setlength(b[1], 2, 2); b[1][1][1] := 'q'; h^ := b; writeln(h^[1][1][1], length(b[1])); dispose(h); end;
procedure p5; var h, g: HG; begin setlength(g.y[1], 2); g.y[1][1] := 'q'; h.y := g.y; writeln(h.y[1][1], length(g.y[1])); end;
procedure p6; var h: array of G1; g: G1; begin setlength(h, 2); setlength(g[1], 2); g[1][1] := 'q'; h[1] := g; writeln(h[1][1][1], length(g[1])); g := h[1]; writeln(length(g[1])); end;

type M = array[0..1, 0..2] of T1; HM = record x: Byte; y: M; end; PM = ^M;
procedure p7; var h: HM; b: M; p: PM; begin setlength(b[1][2], 2); b[1, 2][1] := 'q'; h.y := b; writeln(h.y[1][2][1]); h.y[0] := b[1]; writeln(h.y[0][2][1]); new(p); p^ := h.y; p^[0] := b[0]; writeln(length(p^[0][2]), p^[1][2][1]); b[0] := p^[1]; b[1] := h.y[0]; writeln(b[0][2][1], b[1][2][1]); dispose(p); end;
begin p1; p2; p3; p4; p5; p6; p7; end.
