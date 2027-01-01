unit uses_order_b_unit;
{$mode objfpc}{$H+}
interface

procedure P(x: Integer); procedure Q; function Fn(x: Integer): Integer; function G: string;
implementation
procedure P(x: Integer); begin write('uses_order_b_unit.P '); end; procedure Q; begin write('uses_order_b_unit.Q '); end; function Fn(x: Integer): Integer; begin Result := x; write('uses_order_b_unit.Fn '); end; function G: string; begin Result := 'uses_order_b_unit.G '; end;
end.
