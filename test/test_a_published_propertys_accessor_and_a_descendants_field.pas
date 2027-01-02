program test_a_published_propertys_accessor_and_a_descendants_field;
{$mode delphi}
uses typinfo, classes;
type
  TA = class(TPersistent) private FV: Integer; protected function GetV: Integer; procedure SetV(x: Integer); published property V: Integer read GetV write SetV; property W: Integer read FV write FV; end;
  TB = class(TA) public GetV: string; SetV: Integer; FV: string; published property W; end;
  TC = class(TB) published property V; end;
function TA.GetV: Integer; begin Result := FV * 10; end;
procedure TA.SetV(x: Integer); begin FV := x + 1; end;
procedure Show(o: TObject);
begin
  SetOrdProp(o, 'V', 4); writeln(o.ClassName, ' ', GetOrdProp(o, 'V'), ' ', GetOrdProp(o, 'W')); SetOrdProp(o, 'W', 9); writeln(GetOrdProp(o, 'V'));
end;
var b: TB; c: TC;
begin
  b := TB.Create; b.GetV := 'g'; b.SetV := 5; b.FV := 'f'; b.V := 2; writeln(b.V, ' ', b.W, ' ', b.GetV, b.SetV, b.FV); Show(b); writeln(b.GetV, b.SetV, b.FV);
  c := TC.Create; c.V := 7; c.GetV := 'x'; writeln(c.V, c.GetV); Show(c); with c do begin V := V + 1; W := W + 1; writeln(V, ' ', W, ' ', GetV); end; b.Free; c.Free;
end.
