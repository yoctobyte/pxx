{ nil where a dynamic array of strings is wanted. }
{$mode delphi}
type TS = array of string;
procedure P(x: Integer; const a: TArray<string>); begin WriteLn(x, Length(a)); end; procedure Q(a: TS); begin WriteLn(Length(a)); end; procedure R(const a: array of string); begin WriteLn(Length(a)); end;
type TC = class procedure M(const a: TS); constructor Create(a: TS); end; procedure TC.M(const a: TS); begin WriteLn(Length(a)); end; constructor TC.Create(a: TS); begin WriteLn(Length(a)); end;
var c: TC; begin P(3, nil); Q(nil); R([]); c := TC.Create(nil); c.M(nil); end.
