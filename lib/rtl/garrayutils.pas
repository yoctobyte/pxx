{ SPDX-License-Identifier: Zlib }
unit garrayutils;
{ Sorting and permutations over anything with [i]: an array or a TVector; of
  fcl-stl by its interface. TCompare.c(a, b) says that a comes before b.
  feature-p-fcl-stl-units }
{$mode objfpc}{$H+}
interface

type
  generic TOrderingArrayUtils<TArr, TValue, TCompare> = class
  private
    class procedure Down(var Arr: TArr; base, i, n: SizeUInt);
    class procedure SortPart(var Arr: TArr; lo, hi: SizeUInt; depth: Integer);
  public
    class procedure Sort(var Arr: TArr; size: SizeUInt);
    class function NextPermutation(var Arr: TArr; size: SizeUInt): Boolean;
  end;

  generic TArrayUtils<TArr, TValue> = class
  public
    class procedure RandomShuffle(Arr: TArr; size: SizeUInt);
  end;

implementation

class procedure TOrderingArrayUtils.Down(var Arr: TArr; base, i, n: SizeUInt);
{ the heap Arr[base..base+n-1]: put its item i where it belongs }
var k: SizeUInt; v: TValue;
begin
  v := Arr[base + i];
  while 2 * i + 1 < n do
  begin
    k := 2 * i + 1;
    if (k + 1 < n) and TCompare.c(Arr[base + k], Arr[base + k + 1]) then Inc(k);
    if not TCompare.c(v, Arr[base + k]) then Break;
    Arr[base + i] := Arr[base + k];
    i := k;
  end;
  Arr[base + i] := v;
end;

class procedure TOrderingArrayUtils.SortPart(var Arr: TArr; lo, hi: SizeUInt; depth: Integer);
{ Arr[lo..hi-1]: quicksort, insertion sort for the short parts, a heap when the
  pivots are bad }
var i, j, n: SizeUInt; p, v: TValue;
begin
  while hi - lo > 16 do
  begin
    if depth = 0 then
    begin
      n := hi - lo;
      i := n div 2;
      while i > 0 do begin Dec(i); Down(Arr, lo, i, n); end;
      while n > 1 do
      begin
        Dec(n);
        v := Arr[lo]; Arr[lo] := Arr[lo + n]; Arr[lo + n] := v;
        Down(Arr, lo, 0, n);
      end;
      Exit;
    end;
    Dec(depth);
    { the median of three }
    i := lo + (hi - lo) div 2;
    if TCompare.c(Arr[i], Arr[lo]) then
    begin v := Arr[i]; Arr[i] := Arr[lo]; Arr[lo] := v; end;
    if TCompare.c(Arr[hi - 1], Arr[i]) then
    begin
      v := Arr[hi - 1]; Arr[hi - 1] := Arr[i]; Arr[i] := v;
      if TCompare.c(Arr[i], Arr[lo]) then
      begin v := Arr[i]; Arr[i] := Arr[lo]; Arr[lo] := v; end;
    end;
    p := Arr[i];
    i := lo; j := hi - 1;
    repeat
      while TCompare.c(Arr[i], p) do Inc(i);
      while TCompare.c(p, Arr[j]) do Dec(j);
      if i < j then
      begin v := Arr[i]; Arr[i] := Arr[j]; Arr[j] := v; Inc(i); Dec(j); end
      else Break;
    until i > j;
    if i = j then Inc(i);
    { lo..i-1 are not after p, i..hi-1 not before it }
    if i - lo < hi - i then begin SortPart(Arr, lo, i, depth); lo := i; end
    else begin SortPart(Arr, i, hi, depth); hi := i; end;
  end;
  i := lo + 1;
  while i < hi do
  begin
    v := Arr[i];
    j := i;
    while (j > lo) and TCompare.c(v, Arr[j - 1]) do
    begin
      Arr[j] := Arr[j - 1];
      Dec(j);
    end;
    Arr[j] := v;
    Inc(i);
  end;
end;

class procedure TOrderingArrayUtils.Sort(var Arr: TArr; size: SizeUInt);
var n: SizeUInt; depth: Integer;
begin
  if size < 2 then Exit;
  depth := 4; n := size;
  while n > 1 do begin Inc(depth, 2); n := n div 2; end;
  SortPart(Arr, 0, size, depth);
end;

class function TOrderingArrayUtils.NextPermutation(var Arr: TArr; size: SizeUInt): Boolean;
var i, j: SizeUInt; v: TValue;
begin
  Result := False;
  if size < 2 then Exit;
  i := size - 1;
  while (i > 0) and not TCompare.c(Arr[i - 1], Arr[i]) do Dec(i);
  if i = 0 then Exit;
  j := size - 1;
  while not TCompare.c(Arr[i - 1], Arr[j]) do Dec(j);
  v := Arr[i - 1]; Arr[i - 1] := Arr[j]; Arr[j] := v;
  j := size - 1;
  while i < j do
  begin
    v := Arr[i]; Arr[i] := Arr[j]; Arr[j] := v;
    Inc(i); Dec(j);
  end;
  Result := True;
end;

class procedure TArrayUtils.RandomShuffle(Arr: TArr; size: SizeUInt);
var i, j: SizeUInt; v: TValue;
begin
  i := size;
  while i > 1 do
  begin
    Dec(i);
    j := Random(Int64(i + 1));
    v := Arr[i]; Arr[i] := Arr[j]; Arr[j] := v;
  end;
end;

end.
