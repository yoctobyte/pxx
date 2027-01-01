program test_delphi_mode_uses_objfpc_generics;
{$mode delphi}{$H+}
uses sysutils, classes, fgl;
type
  TItem = class N: Integer; constructor Create(A: Integer); end;
  TItems = TFPGObjectList<TItem>;
  TMine<T> = class(TFPGList<T>) function Twice: Integer; end;
  TNames = class(TFPGMap<string, Integer>) end;
constructor TItem.Create(A: Integer); begin N := A; end;
function TMine<T>.Twice: Integer; begin Result := Count * 2; end;
function Cmp(const A, B: Integer): Integer; begin Result := B - A; end;
function Sum(l: TFPGList<Integer>): Integer; var i: Integer; begin Result := 0; for i in l do Inc(Result, i); end;
var l: TFPGList<Integer>; o: TItems; m: TNames; s: TFPGList<string>; t: TMine<Double>; i, a, b: Integer; mm: TFPGMap<Integer, TItem>;
begin
  l := TFPGList<Integer>.Create; for i := 1 to 5 do l.Add(i * 3 mod 7); l.Sort(Cmp); for i := 0 to l.Count - 1 do write(l[i], ' '); writeln(Sum(l), ' ', l.IndexOf(6));
  a := 1; b := 2; if (a < b) and (b > a) then writeln('cmp'); if l.Count < b then writeln('no') else if l.Count > b then writeln('yes');
  o := TItems.Create(True); o.Add(TItem.Create(4)); o.Add(TItem.Create(9)); writeln(o[1].N, ' ', o.Count); o.Delete(0); writeln(o[0].N); o.Free;
  m := TNames.Create; m.Sorted := True; m.Add('b', 2); m['a'] := 1; m['c'] := 3; for i := 0 to m.Count - 1 do write(m.Keys[i], '=', m.Data[i], ' '); writeln;
  s := TFPGList<string>.Create; s.Add('x'); s.Insert(0, 'y'); writeln(s.First, s.Last); t := TMine<Double>.Create; t.Add(1.5); t.Add(2); writeln(t.Twice, t[0]:5:2);
  mm := TFPGMap<Integer, TItem>.Create; mm.Add(5, TItem.Create(50)); writeln(mm[5].N, ' ', mm.IndexOf(6));
end.
