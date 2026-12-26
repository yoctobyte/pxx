{ Defaults of Char parameters. }
program dc4;
{$mode objfpc}{$H+}
const Sep = ';';
type
  IX = interface function M(c: Char = 'm'): string; end;
  T = class(TInterfacedObject, IX)
    function M(c: Char = 'm'): string; virtual;
    class function A(const s: string; d: Char = ','): string; static;
    constructor Create(c: Char = 'k');
  end;
  R = class function G(a: Integer = 1; c: Char = #9): Integer; end;
function T.M(c: Char): string; begin Result := 'M' + c; end;
class function T.A(const s: string; d: Char): string; begin Result := s + d; end;
constructor T.Create(c: Char); begin inherited Create; Write('<', c, '>'); end;
function R.G(a: Integer; c: Char): Integer; begin Result := a * 100 + Ord(c); end;
function F(c: Char = 'f'; d: Char = Sep; e: Char = #65; s: string = 'q'; w: WideChar = 'w'): string;
begin Result := string(c) + d + e + s + Char(Ord(w)); end;
function V(c: Char = Chr(66); p: PChar = 'z'; b: AnsiChar = ''''): string; begin Result := c + p + b; end;
var x: T; i: IX; g: R;
begin
  g := R.Create; x := T.Create; i := x; WriteLn(x.M, x.M(), x.M('z'), i.M, i.M(), T.A('s'), T.A('s', '.'));
  WriteLn(F, F(), F('1'), F('1', '2'), F('1', '2', '3', '4', '5'), V, V('v'), g.G, ' ', g.G(2));
end.
