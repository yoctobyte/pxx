{$mode delphi}
type TM = function(a: Integer): Integer of object; TF = function(a: Integer): Integer;
 TC = class class function K(m: TM): Integer; overload; class function K(f: TF): Integer; overload; function J(m: TM): Integer; overload; function J(f: TF): Integer; overload; constructor Create(m: TM); overload; constructor Create(f: TF); overload; function Me(a: Integer): Integer; end;
class function TC.K(m: TM): Integer; begin Result := m(1) + 100; end; class function TC.K(f: TF): Integer; begin Result := f(1); end;
function TC.J(m: TM): Integer; begin Result := m(1) + 100; end; function TC.J(f: TF): Integer; begin Result := f(1); end;
constructor TC.Create(m: TM); begin WriteLn('m', m(1)); end; constructor TC.Create(f: TF); begin WriteLn('f', f(1)); end;
function TC.Me(a: Integer): Integer; begin Result := a + 50; end;
function P(a: Integer): Integer; begin Result := a + 7; end;
function Z(m: TM): Integer; overload; begin Result := m(1) + 100; end; function Z(f: TF): Integer; overload; begin Result := f(1); end;
var c: TC; vf: TF; vm: TM;
begin
  c := TC.Create(P); c := TC.Create(c.Me); WriteLn(TC.K(P), ' ', TC.K(c.Me)); WriteLn(c.J(P), ' ', c.J(c.Me)); WriteLn(Z(P), ' ', Z(c.Me));
  vf := P; vm := c.Me; WriteLn(TC.K(vf), ' ', TC.K(vm), ' ', c.J(vf), ' ', c.J(vm), ' ', Z(vf), ' ', Z(vm)); c := TC.Create(vf); c := TC.Create(vm);
end.
