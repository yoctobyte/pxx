{ Generics.Defaults; fpc 3.2.2 has none of it }
{$mode delphi}
uses Generics.Defaults;
var c: IComparer<Integer>; f: TComparison<Integer>;
begin f := function(const a, b: Integer): Integer begin Result := b - a; end; WriteLn(f(1, 5)); c := TComparer<Integer>.Construct(f); WriteLn(c.Compare(1, 5)); 
c := TComparer<Integer>.Construct(function(const a, b: Integer): Integer begin Result := b - a; end); WriteLn(c.Compare(2, 5)); end.
