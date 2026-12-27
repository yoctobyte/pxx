{ results, fields, elements, operators }
{$mode objfpc}{$modeswitch advancedrecords}
type TR = record Lo, Hi: Integer; type TE = record FC, FH: Integer; function MoveNext: Boolean; property Current: Integer read FC; end; function GetEnumerator: TE; function Me: TR; end; TA = array of TR;
function TR.TE.MoveNext: Boolean; begin Inc(FC); Result := FC <= FH; end; function TR.GetEnumerator: TE; begin Result.FC := Lo - 1; Result.FH := Hi; end; function TR.Me: TR; begin Result := Self; Inc(Result.Hi); end;
operator +(const a: TR; b: Integer): TR; begin Result := a; Inc(Result.Hi, b); end;
function F: TR; begin Result.Lo := 7; Result.Hi := 9; end;
var r: TR; i: Integer; p: ^TR; a: TA; c: record q: TR; end;
begin r.Lo := 2; r.Hi := 4; for i in F do Write(i); for i in F() do Write(i); for i in r.Me do Write(i); p := @r; for i in p^ do Write(i); SetLength(a, 1); a[0] := r; for i in a[0] do Write(i); c.q := r; for i in c.q do Write(i); for i in r + 2 do Write(i); WriteLn; end.
