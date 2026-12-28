{ a PChar is no record: it was read as one }
{$mode objfpc}{$H+}
type TR = record s: string; end;
procedure P(const r: TR); begin WriteLn(r.s); end;
var pc: PChar;
begin pc := 'x'; P(pc); end.
