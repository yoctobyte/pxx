{$mode objfpc}{$H+}
unit genericconstbase;
interface
type generic TV<T> = class FC: SizeUInt; function NC: SizeUInt; end;
implementation
function TV.NC: SizeUInt;
const cSmall = 1*1024*1024; cBig = 256*1024*1024;
var ds: SizeUInt;
begin ds := FC * SizeOf(T); if FC = 0 then Result := 4 else if ds < cSmall then Result := FC * 2 else if ds < cBig then Result := FC + FC div 8 else Result := FC + FC div 16; end;
end.
