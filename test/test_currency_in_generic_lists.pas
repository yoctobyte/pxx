program test_currency_in_generic_lists;
{$mode objfpc}{$H+}
uses sysutils, fgl, fpexprpars, generics.collections, generics.defaults, math;
var l: specialize TList<Currency>; f: specialize TFPGList<Currency>; d: specialize TDictionary<string, Currency>; k: specialize TDictionary<Currency, Integer>; c, z: Currency; i: Integer; p: TFPExpressionParser; a: specialize TArray<Currency>; q: specialize TQueue<Currency>; pr: specialize TPair<string, Currency>;
begin
  l := specialize TList<Currency>.Create; l.Add(3.5); l.Add(-1.25); l.Add(2); l.Add(2.0001); l.Sort; for c in l do write(c:0:4, ' '); writeln; writeln(l.IndexOf(2), ' ', l.Contains(2.0001), ' ', l.IndexOf(7)); a := l.ToArray; z := 0; for c in a do z := z + c; writeln(z:0:4);
  f := specialize TFPGList<Currency>.Create; f.Add(1.5); f.Add(922337203685477.5); writeln(f[1]:0:4, ' ', f.IndexOf(1.5)); f[0] := f[1] - 1; writeln(f[0]:0:4);
  d := specialize TDictionary<string, Currency>.Create; d.Add('a', 1.1); d.Add('b', d['a'] * 3); writeln(d['b']:0:4, ' ', d.TryGetValue('a', z), ' ', z:0:4); for pr in d do z := z + pr.Value; writeln(z:0:4);
  k := specialize TDictionary<Currency, Integer>.Create; k.Add(1.1, 5); k.Add(2, 6); c := 1; c := c + 0.1; writeln(k[c], ' ', k.ContainsKey(2), ' ', k.ContainsKey(2.1)); q := specialize TQueue<Currency>.Create; q.Enqueue(4.25); q.Enqueue(c); writeln(q.Dequeue:0:4, ' ', q.Peek:0:4);
  p := TFPExpressionParser.Create(nil); p.BuiltIns := [bcMath]; p.Identifiers.AddCurrencyVariable('m', 12.34); p.Expression := 'm * m'; writeln(p.AsCurrency:0:4); p.Expression := 'm + 1'; writeln(p.AsCurrency:0:4); p.Expression := 'm > 12'; writeln(p.AsBoolean);
  c := 2.5; writeln(Max(c, 3):0:4, ' ', Min(c, 2.25):0:4, ' ', Sign(-c), ' ', IsZero(c), ' ', CompareValue(c, 2.5), ' ', InRange(c, 1, 3), ' ', EnsureRange(c, 3, 4):0:4, ' ', Ceil(c), ' ', Floor(-c), ' ', Power(c, 2):0:3, ' ', SimpleRoundTo(c / 3, -2):0:4, ' ', RoundTo(c, 0):0:2, ' ', Sqrt(c):0:5, ' ', Sin(c):0:5);
end.
