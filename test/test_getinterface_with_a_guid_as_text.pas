{ a string constant as the IID }
{$mode objfpc}
const G: TGuid = '{11111111-2222-3333-4444-555555555555}';
  SG = '{11111111-2222-3333-4444-555555555555}';
type IA = interface [SG] procedure P; end;
  TA = class(TInterfacedObject, IA) procedure P; end;
procedure TA.P; begin writeln('P'); end;
procedure Q(o: TObject);
var i: IA;
begin if not o.GetInterface(SG, i) then writeln('no') else i.P; end;
begin Q(TA.Create); end.
