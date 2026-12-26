{ string and integer defaults of a virtual method }
{$mode objfpc}{$H+}
type TA = class S: string; function P(X: string; C: TClass; const H: string = ''): TObject; virtual; overload; procedure G; function Q(X: string; const H: string = 'h'; K: Integer = 3): Integer; virtual; end;
TB = class(TA) function P(X: string; C: TClass; const H: string = ''): TObject; override; end;
function TA.P(X: string; C: TClass; const H: string): TObject; begin WriteLn('A', X, C = nil, '<', H, '>'); Result := nil; end;
function TB.P(X: string; C: TClass; const H: string): TObject; begin WriteLn('B', X, C = nil, '<', H, '>'); Result := Self; end;
function TA.Q(X: string; const H: string; K: Integer): Integer; begin WriteLn(X, H, K); Result := K; end;
procedure TA.G; begin P(S, nil); P(S, TObject); P('l', nil); if P(S, nil) = nil then WriteLn('nil'); Q(S); Q(S, 'z'); Q('a' + S); end;
var a: TA; begin a := TA.Create; a.S := 'src'; a.G; a.P(a.S, nil); a.Q(a.S); a := TB.Create; a.S := 'bb'; a.G; end.
