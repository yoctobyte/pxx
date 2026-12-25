{ procedure I.A = QA, with bodies that leave their headers out. }
{$mode delphi}{$H+}
type I1 = interface procedure A(x: Integer; const s: string); function B(var y: Integer): string; end;
 T = class(TInterfacedObject, I1) procedure QA(x: Integer; const s: string); function QB(var y: Integer): string; procedure I1.A = QA; function I1.B = QB; end;
procedure T.QA; begin WriteLn(x, s); end;
function T.QB; begin Inc(y); Result := 'r'; end;
var i: I1; k: Integer;
begin i := T.Create; i.A(3, 'q'); k := 4; WriteLn(i.B(k), k); end.
