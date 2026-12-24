{$mode objfpc}{$H+}
type TR = record s: string; end;
var a: array of string; b: array of Integer; r: array of TR; v: Variant; aa: array of array of string;
  procedure P; var l: array of string; begin SetLength(l, 2); l[0] := 'x'; Finalize(l); WriteLn(Length(l)); Initialize(l); end;
begin SetLength(a, 3); a[1] := 'q'; Finalize(a); WriteLn(Length(a)); SetLength(b, 3); Finalize(b); WriteLn(Length(b)); SetLength(r, 2); r[1].s := 'z'; Finalize(r); WriteLn(Length(r)); SetLength(aa, 2, 2); aa[1][1] := 'k'; Finalize(aa[1]); WriteLn(Length(aa[1])); Finalize(aa); WriteLn(Length(aa)); P; end.
