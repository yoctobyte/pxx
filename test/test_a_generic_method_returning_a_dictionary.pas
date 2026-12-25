{ Group<K, V>: TDictionary<K, V>. }
{$mode delphi}
uses SysUtils, Generics.Collections;
type
  TFold<T, A> = function(const acc: A; const x: T): A;
  TCmp<T> = function(const a, b: T): Integer;
  TUtil = class
    class procedure Swap<T>(var a, b: T); static;
    class function Reduce<T, A>(const l: TArray<T>; const init: A; f: TFold<T, A>): A; static;
    class procedure Sort<T>(var l: TArray<T>; c: TCmp<T>); static;
    class function IndexOf<T>(const l: TArray<T>; const x: T; c: TCmp<T>): Integer; static;
    class function Group<K, V>(const ks: TArray<K>; const vs: TArray<V>): TDictionary<K, V>; static;
  end;
class procedure TUtil.Swap<T>(var a, b: T); var t1: T; begin t1 := a; a := b; b := t1; end;
class function TUtil.Reduce<T, A>(const l: TArray<T>; const init: A; f: TFold<T, A>): A; var x: T; begin Result := init; for x in l do Result := f(Result, x); end;
class procedure TUtil.Sort<T>(var l: TArray<T>; c: TCmp<T>); var i, j: Integer; x: T; begin for i := 1 to High(l) do begin x := l[i]; j := i - 1; while (j >= 0) and (c(l[j], x) > 0) do begin l[j + 1] := l[j]; Dec(j); end; l[j + 1] := x; end; end;
class function TUtil.IndexOf<T>(const l: TArray<T>; const x: T; c: TCmp<T>): Integer; var i: Integer; begin for i := 0 to High(l) do if c(l[i], x) = 0 then Exit(i); Result := -1; end;
class function TUtil.Group<K, V>(const ks: TArray<K>; const vs: TArray<V>): TDictionary<K, V>; var i: Integer; begin Result := TDictionary<K, V>.Create; for i := 0 to High(ks) do Result.AddOrSetValue(ks[i], vs[i]); end;
function AddLen(const a: Integer; const s: string): Integer; begin Result := a + Length(s); end; function Join(const a: string; const s: string): string; begin Result := a + s + ';'; end;
function CmpS(const a, b: string): Integer; begin Result := CompareStr(a, b); end; function CmpI(const a, b: Integer): Integer; begin Result := a - b; end;
var s: TArray<string>; n: TArray<Integer>; d: TDictionary<string, Integer>; a, b: Integer; x, y: string;
begin
  s := TArray<string>.Create('pear', 'fig', 'apple'); n := TArray<Integer>.Create(3, 1, 2);
  a := 1; b := 2; TUtil.Swap<Integer>(a, b); x := 'l'; y := 'r'; TUtil.Swap<string>(x, y); WriteLn(a, b, x, y);
  WriteLn(TUtil.Reduce<string, Integer>(s, 0, AddLen), ' ', TUtil.Reduce<string, string>(s, '', Join));
  TUtil.Sort<string>(s, CmpS); TUtil.Sort<Integer>(n, CmpI); for x in s do Write(x, ' '); for a in n do Write(a); WriteLn; WriteLn(TUtil.IndexOf<string>(s, 'fig', CmpS), TUtil.IndexOf<Integer>(n, 9, CmpI));
  d := TUtil.Group<string, Integer>(s, n); WriteLn(d['fig'], d['pear'], d.Count); d.Free;
end.
