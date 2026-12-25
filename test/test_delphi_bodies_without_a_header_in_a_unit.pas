{ ...in units, generic classes and records; an overloaded name keeps its own header. }
program h2;
{$mode delphi}{$H+}
uses uunit_omitted_headers;
var u: TU<string>; w: TU<Integer>; s: string; p: TP;
begin u := TU<string>.Create; u.Put('x'); WriteLn(u.Get(1)); w := TU<Integer>.Create; w.Put(9); WriteLn(w.Get(2)); p := TP.Mk(4); WriteLn(p.Dbl(3), Free1(6, 7)); s := 'k'; Free2(s); WriteLn(s); Ov; Ov(5); end.
