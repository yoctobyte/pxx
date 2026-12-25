{$mode objfpc}{$H+}
unit uunit_member_vis; interface
type TV = class private FPr: Integer; function PrM: Integer; strict private FSt: Integer; protected FPt: Integer; public FPu: Integer; class var PrCV: Integer; private class var PvCV: Integer; end;
implementation
function TV.PrM: Integer; begin Result := 500; end;
end.
