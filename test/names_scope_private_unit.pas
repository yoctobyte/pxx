unit names_scope_private_unit;
{$mode objfpc}{$H+}
interface
type TAnc = class private Hid: Integer; protected Prot: Integer; public Pub: Integer; constructor Create; end;
var Hid: Integer = 901; Prot: Integer = 902; Pub: Integer = 903;
implementation
constructor TAnc.Create; begin Hid := 1; Prot := 2; Pub := 3; end;
end.
