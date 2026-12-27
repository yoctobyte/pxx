{ TSortedList, pairs, TryAdd }
{$mode delphi}
uses SysUtils, Classes, Generics.Collections, Generics.Defaults;
type TR = record K: Integer; S: string; end;
function CmpR(constref a, b: TR): Integer; begin Result := a.K - b.K; end;
var l: TSortedList<string>; n: TSortedList<Integer>; s: string; i: Integer; r: TSortedList<TR>; v: TR; src: TList<Integer>;
const Words: array[0..4] of string = ('pear', 'fig', 'apple', 'kiwi', 'fig');
begin l := TSortedList<string>.Create; l.Duplicates := dupAccept; for s in Words do Write(l.Add(s), ' '); WriteLn; for s in l do Write(s, ' '); WriteLn(l.Count, ' ', l.Sorted, ' ', Ord(l.SortStyle), ' ', l.ConsistencyCheck);
try l.Insert(0, 'x'); WriteLn('no'); except on e: EListError do WriteLn('E ', l.Count); end; try l.Exchange(0, 1); WriteLn('no'); except on e: EListError do WriteLn('E'); end;
l.Sorted := False; l.Add('aaa'); l.Insert(0, 'zz'); WriteLn(l[0], l[l.Count - 1], l.Sorted); l.SortStyle := cssAuto; WriteLn(l[0], l[l.Count - 1], ' ', l.IndexOf('kiwi')); l.Free;
n := TSortedList<Integer>.Create; n.AddRange([5, 3, 9, 3, 1]); for i in n do Write(i, ' '); WriteLn(n.Count, ' ', Ord(n.Duplicates)); n.Duplicates := dupError; try n.Add(9); WriteLn('no'); except on e: EListError do WriteLn('dup'); end;
n.Delete(0); n.Remove(5); WriteLn(n.Count, n[0], n[1]);
src := TList<Integer>.Create; src.AddRange([4, 2, 8]); n.Free; n := TSortedList<Integer>.Create(src); WriteLn(n[0], n[1], n[2]); n.Free; src.Free;
r := TSortedList<TR>.Create(TComparer<TR>.Construct(CmpR)); for i := 9 downto 1 do begin v.K := i * 7 mod 10; v.S := IntToStr(i); r.Add(v); end; for v in r do Write(v.K, v.S, ' '); WriteLn; r.Free; end.
