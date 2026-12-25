{ Dynamic arrays, fields and parameters. }
{$mode objfpc}{$H+}
type TR = record F: array of PChar; G: array[0..4] of PChar; end; procedure R(const a: array of PChar); begin Write(Length(a), High(a), ' '); end; procedure V(a: array of PChar); begin Write(Length(a), ' '); end; var d: array of PChar; f: array[0..2] of PChar; r1: TR; w: array of PWideChar; begin SetLength(d, 4); d[0] := 'abc'; f[0] := 'xy'; Write(Length(d), Length(f), Length(d[0]), Length(f[0]), ' '); R(d); R(f); V(d); SetLength(r1.F, 6); Write(Length(r1.F), Length(r1.G)); SetLength(w, 2); WriteLn(Length(w)); end.
