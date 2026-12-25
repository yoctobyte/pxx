{ TArrayHelper<T>: Sort and BinarySearch. }
{$mode delphi}{$H+}
uses SysUtils, Generics.Collections, Generics.Defaults;
type TDesc = class(TInterfacedObject, IComparer<Integer>) function Compare(constref a, b: Integer): Integer; end; THI = TArrayHelper<Integer>; THS = TArrayHelper<string>;
function TDesc.Compare(constref a, b: Integer): Integer; begin Result := b - a; end;
var a: TArray<Integer>; f: array[0..4] of Integer = (5, 1, 4, 2, 3); s: array of string; i: SizeInt; r: TBinarySearchResult; c: IComparer<Integer>; k: Integer;
begin a := TArray<Integer>.Create(9, 3, 7, 1, 5); THI.Sort(a); for k in a do Write(k); WriteLn; for k := 0 to 10 do Write(THI.BinarySearch(a, k, i), i, ' ', THI.BinarySearch(a, k, r), r.CandidateIndex, r.FoundIndex, ' '); WriteLn;
 c := TDesc.Create; THI.Sort(a, c); for k in a do Write(k); WriteLn(THI.BinarySearch(a, 7, i, c), i); THI.Sort(f, c, 1, 3); for k in f do Write(k); WriteLn; SetLength(s, 3); s[0] := 'pear'; s[1] := 'fig'; s[2] := 'apple'; THS.Sort(s); WriteLn(s[0], s[1], s[2], THS.BinarySearch(s, 'fig', i), i); a := nil; WriteLn(THI.BinarySearch(a, 1, r), r.CandidateIndex); end.
