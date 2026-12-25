{ Length of an array of Char reached through a field, an index or a pointer. }
{$mode objfpc}{$H+}
type TG = array of array of Char; TR = array of Char; TB = array of array of Byte; TW = array of array of WideChar; TF = array[0..2] of TR; TRec = record a: TR; g: TG; end;
var g: TG; r: TR; b: TB; w: TW; f: TF; q: TRec; p: ^TR; i: Integer; g3: array of TG;
procedure P1(const x: TG); begin WriteLn(Length(x[1]), High(x[1])); end;
begin
  SetLength(g, 2, 3); SetLength(r, 4); SetLength(b, 2, 3); SetLength(w, 2, 5); SetLength(f[1], 6); SetLength(q.a, 7); SetLength(q.g, 2, 8);
  WriteLn(Length(g), Length(g[0]), Length(g[1]), High(g[0]), Low(g[0])); WriteLn(Length(r), High(r), Length(b[1]), Length(w[1]), High(w[1]));
  WriteLn(Length(f[1]), Length(q.a), Length(q.g[1]), High(q.g[1])); p := @r; WriteLn(Length(p^)); P1(g); i := 1; WriteLn(Length(g[i]), Length(g[i - 1]));
  SetLength(g3, 2, 2, 9); WriteLn(Length(g3[1]), Length(g3[1][0]), Length(g3[1, 1])); SetLength(g[1], 12); WriteLn(Length(g[1]));
end.
