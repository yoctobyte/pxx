program test_a_strict_private_field_named_like_an_inherited_one;
{$mode delphi}
type
  TUA = class F: Integer; G: Integer; end;
  TUB = class(TUA) strict private F: string; public procedure SetAll; end;
  TV = class(TUB) procedure Q; end;
procedure TUB.SetAll; begin F := 'pf'; TUA(Self).F := 33; writeln(F, ' ', TUA(Self).F, ' ', PtrUInt(@F) - PtrUInt(@TUA(Self).F)); end;
procedure TV.Q; begin writeln(F); end;
var c: TUB; a: TUA; v: TV;
begin c := TUB.Create; c.SetAll; a := c; writeln(a.F, ' ', c.F); v := TV.Create; v.SetAll; v.Q; end.
