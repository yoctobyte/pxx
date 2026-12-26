{ property P write SetIt; and property A read GI2; default; }
{$mode objfpc}{$H+}
type TA = class protected F, G: Integer; function Get: Integer; virtual; procedure SetIt(v: Integer); function GI(i: Integer): Integer; public property P: Integer read F; property Q: Integer read F write F; property A[i: Integer]: Integer read GI; end;
 TB = class(TA) protected function Dbl: Integer; function GI2(i: Integer): Integer; public property P write SetIt; property Q read Dbl; property A read GI2; default; end;
 TC = class(TB) public property P read G write G default 3; property Q; end;
function TA.Get: Integer; begin Result := F; end; procedure TA.SetIt(v: Integer); begin F := v * 2; end; function TA.GI(i: Integer): Integer; begin Result := i; end;
function TB.Dbl: Integer; begin Result := F * 100; end; function TB.GI2(i: Integer): Integer; begin Result := i * i; end;
var b: TB; c: TC; a: TA; begin b := TB.Create; b.P := 5; WriteLn(b.P, ' ', b.Q); b.Q := 3; WriteLn(b.P, ' ', b.Q, ' ', b.A[4], b[5]); a := b; WriteLn(a.Q, a.A[4]); c := TC.Create; c.P := 8; WriteLn(c.P, ' ', c.Q); c.Q := 2; WriteLn(c.P, ' ', c.Q); end.
