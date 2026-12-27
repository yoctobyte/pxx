unit genericmap3;
{$mode delphi}{$H+}
interface
uses genericmap2, genericmap1;
function Go: Integer;
implementation
type TQ = record a: TNr; end;
function Go: Integer; var m: TMap; q: TQ; begin q.a := Nr; m := TMap.Create; Result := m.Find('c') + q.a; end;
end.
