unit ugeneric_then_nongeneric; {$mode objfpc}{$H+}
interface
type generic TT<T> = class class function A(x: T): T; end;
     TL = specialize TT<LongInt>;
procedure Test;
implementation
class function TT.A(x: T): T; begin Result := x; end;
procedure Test; begin WriteLn(specialize TT<String>.A('h')); end;
end.
