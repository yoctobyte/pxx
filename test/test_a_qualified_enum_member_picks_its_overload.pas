{$mode objfpc}{$H+}{$scopedenums on}{$modeswitch typehelpers}
type E = (None, Two); 
T = class procedure S(n: Int64); overload; procedure S(o: E); overload; end;
H = type helper for string procedure S(n: Int64); overload; procedure S(o: E); overload; end;
procedure T.S(n: Int64); begin WriteLn('n', n); end;
procedure T.S(o: E); begin WriteLn('e', Ord(o)); end;
procedure H.S(n: Int64); begin WriteLn('n', n); end;
procedure H.S(o: E); begin WriteLn('e', Ord(o)); end;
procedure F(n: Int64); overload; begin WriteLn('n', n); end;
procedure F(o: E); overload; begin WriteLn('e', Ord(o)); end;
var x: T; v: E; s: string;
begin x := T.Create; x.S(E.Two); v := E.Two; x.S(v); x.S(1); F(E.Two); F(v); F(1); s.S(E.Two); s.S(1); s.S(v); end.
