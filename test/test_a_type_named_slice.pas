{$mode objfpc}{$H+}
{ a type named like the intrinsic Slice: `Slice(x)` is a cast }
type
  Slice = class N: Integer; end;
var o: TObject; s: Slice;
begin
  s := Slice.Create;
  s.N := 5;
  o := s;
  WriteLn(Slice(o).N);
  s.Free;
end.
