program test_copies_of_arrays_of_char_rows; {$mode objfpc}{$H+}
type U1 = array[0..1] of Char; U2 = array[0..2] of U1; R = record a: Byte; u: U2; end; PU = ^U2; 
var i, j, k: Integer; 
procedure fill(out u: U2; b: Integer); begin for j := 0 to 2 do for k := 0 to 1 do u[j][k] := chr(b + j * 2 + k); end;
procedure show(const u: U2); begin for j := 0 to 2 do for k := 0 to 1 do write(u[j][k]); write(' '); end;
function f: U2; begin fill(f, 97); end;
procedure c0; var b: array of U2; r1: R; p: PU; begin setlength(b, 2); fill(b[1], 65); r1.u := b[1]; show(r1.u); new(p); p^ := b[1]; show(p^); p^ := r1.u; b[0] := p^; show(b[0]); end;
procedure c1; var b: array[0..1] of U2; r1: R; p: PU; e: U2; begin fill(b[1], 65); r1.u := b[1]; show(r1.u); new(p); p^ := b[1]; show(p^); e := p^; show(e); e := r1.u; show(e); b[0] := e; show(b[0]); end;
procedure c2; var b: array of R; e: U2; begin setlength(b, 2); b[1].u := f; show(b[1].u); e := b[1].u; show(e); b[0].u := e; show(b[0].u); e := f; show(e); end;
procedure c3; var e: U2; c: U1; s: string; begin e := f; c := e[1]; s := e[2]; write(s, c, e[0]); e[1] := 'zz'; e[2] := 'q'; show(e); writeln(e[1] = 'zz', length(s)); s := c + e[0]; write(s); end;
procedure c4; var d: array of array of U2; e: U2; begin setlength(d, 2, 2); fill(d[1][1], 65); e := d[1][1]; show(e); d[0][0] := d[1][1]; show(d[0][0]); end;
procedure c5; var x: array[0..1, 0..1, 0..1] of Char; y: array[0..1, 0..1] of Char; begin for i := 0 to 1 do for j := 0 to 1 do for k := 0 to 1 do x[i, j, k] := chr(65 + i * 4 + j * 2 + k); y := x[1]; write(y[0], y[1]); x[0] := y; write(x[0][1], x[0, 0, 1]); end;
begin c0; writeln; c1; writeln; c2; writeln; c3; writeln; c4; writeln; c5; writeln; writeln; end.
