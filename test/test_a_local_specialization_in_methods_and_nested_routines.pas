{ in methods and nested routines }
{$mode objfpc}{$H+}
uses SysUtils, Generics.Collections;
type TC = class procedure Go(n: Integer); end;
  generic TB<T> = class F: T; function G: T; end;
function TB.G: T; begin Result := F; end;
procedure TC.Go(n: Integer);
type TR = record A: Integer; S: string; end; TL = specialize TList<TR>; TD = specialize TDictionary<string, Integer>; TBI = specialize TB<Integer>;
var l: TL; r: TR; d: TD; b: TBI; i: Integer;
  procedure Inner; type TL2 = specialize TList<string>; var q: TL2; begin q := TL2.Create; q.Add('in'); WriteLn(q[0], q.Count); q.Free; end;
begin l := TL.Create; for i := 1 to n do begin r.A := i; r.S := IntToStr(i * i); l.Add(r); end; WriteLn(l[n - 1].S, l.Count); l.Free;
d := TD.Create; d.Add('x', 4); WriteLn(d['x']); d.Free; b := TBI.Create; b.F := 8; WriteLn(b.G); b.Free; Inner; end;
function Q: Integer; type TL = specialize TList<Integer>; var l: TL; begin l := TL.Create; l.Add(3); l.Add(4); Result := l[0] * l[1]; l.Free; end;
function Q2: string; type TL = specialize TList<string>; var l: TL; begin l := TL.Create; l.Add('a'); l.Add('b'); Result := l[1] + l[0]; l.Free; end;
var c: TC;
begin c := TC.Create; c.Go(3); c.Free; WriteLn(Q, Q2); end.
