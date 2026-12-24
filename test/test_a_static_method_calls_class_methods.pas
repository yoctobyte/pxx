{$mode objfpc}
type TC = class class procedure P; class procedure S; static; class function W(z: Integer): Integer; static; class function N(k: Integer): Integer; constructor Create(q: Integer); class function Mk(q: Integer): TC; static; class constructor Boot;  class var Seen: string; class procedure V; virtual; end; TD = class(TC) class procedure V; override; end;
class procedure TC.P; begin WriteLn('P ', ClassName); end;
class procedure TC.V; begin WriteLn('V ', ClassName); end;
class procedure TD.V; begin WriteLn('DV ', ClassName); end;
class procedure TC.S; begin P; V; WriteLn(ClassName); end;
class function TC.N(k: Integer): Integer; begin Result := k * 10; WriteLn('N of ', ClassName); end;
class function TC.W(z: Integer): Integer; begin P; Result := N(z) + 1; end;
constructor TC.Create(q: Integer); begin WriteLn('made ', q); end;
class function TC.Mk(q: Integer): TC; begin Result := Create(q); end;
class constructor TC.Boot; begin P; V; Seen := ClassName + '!'; WriteLn(N(2)); end;
begin WriteLn(TC.Seen, TC.W(4)); TD.Mk(9).Free; TC.S; TD.S; end.
