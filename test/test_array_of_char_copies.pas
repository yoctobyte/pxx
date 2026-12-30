program test_array_of_char_copies;
{$mode objfpc}{$H+}
type TA = array[0..2] of Char; TN = array[0..1] of TA; TD = array of TA; TR = record z: Byte; n: TN; end;
function Same(x: TA): TA; begin Result := x; end;
function Same2(const x: TA): TA; var t: TA; begin t := x; Same2 := t; end;
procedure W(const n: string; const a: TA); var i: Integer; begin Write(n, ' '); for i := 0 to 2 do Write(Ord(a[i]), ' '); WriteLn; end;
var a, b: TA; x: TN; p: ^TA; r: TR; d: TD; s: string; i: Integer;
begin
  i := 1; s := ''; if Length(s) > 5 then WriteLn(s); a[0] := 'a'; a[1] := #0; a[2] := 'c'; b := a; W('b:=a', b); b[2] := 'z'; b := Same(a); W('b:=S', b); b := Same2(a); W('S2', b); a := Same(a); W('a:=S', a);
  x[1] := a; W('row', x[1]); x[0] := Same(a); W('rowF', x[0]); New(p); p^ := a; W('p', p^); p^ := Same(a); W('pF', p^); b := p^; W('b:=p', b); r.n := x; W('rn', r.n[1]); r.n[0] := Same(r.n[i]); W('rnF', r.n[0]);
  SetLength(d, 2); d[1] := a; W('d', d[1]); d[0] := Same(d[1]); W('dF', d[0]); b := d[i]; W('b:=d', b); b := 'xy'; W('lit', b); s := 'pq'; b := s; W('str', b); s := b; WriteLn(Length(s)); W('arg', Same(a)); WriteLn(Same(b)[1]);
end.
