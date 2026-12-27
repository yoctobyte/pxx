{ one body each }
{$mode objfpc}
type TC = class procedure P(x: Integer); procedure P(s: string); end;
procedure F(x: Integer); forward;
procedure G; begin F(2); end;
procedure F(x: Integer); procedure N; begin WriteLn('n1'); end; begin WriteLn('F', x); N; end;
procedure H; procedure N; begin WriteLn('n2'); end; begin N; end;
procedure F(x: string); begin WriteLn('S', x); end;
procedure TC.P(x: Integer); begin WriteLn('P', x); end; procedure TC.P(s: string); begin WriteLn('Ps', s); end;
procedure Move(a, b: Integer); begin WriteLn(a + b); end;
var c: TC; begin G; H; F('a'); Move(1, 2); c := TC.Create; c.P(1); c.P('x'); c.Free; end.
