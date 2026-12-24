{$mode objfpc}{$H+}
type TA = class n: LongInt; constructor Create; virtual; class function Nm: string; virtual; end; TB = class(TA) constructor Create; override; class function Nm: string; override; end;
  TR = record c: class of TA; x: LongInt; end; TArr = array[0..1] of class of TA; TH = class k: class of TA; end;
constructor TA.Create; begin n := 1; end; class function TA.Nm: string; begin Result := 'TA'; end;
constructor TB.Create; begin n := 2; end; class function TB.Nm: string; begin Result := 'TB'; end;
var c: class of TA; r: TR; a: TArr; d: array of class of TA; o: TA; h: TH; b: class of TObject;
procedure P; var l: class of TA; begin l := TB; WriteLn(l.Nm, l.Create.n); end;
begin
  c := TB; o := c.Create; WriteLn(o.n, c.Nm, o.ClassName); r.c := TA; WriteLn(r.c.Nm); a[1] := TB; WriteLn(a[1].Nm); SetLength(d, 1); d[0] := TB; WriteLn(d[0].Nm, d[0].Create.n);
  h := TH.Create; h.k := TB; WriteLn(h.k.Nm, h.k.Create.n); b := TB; WriteLn(b.ClassName, b.InheritsFrom(TA)); P; if c = TB then WriteLn('eq'); c := nil; WriteLn(c = nil);
end.
