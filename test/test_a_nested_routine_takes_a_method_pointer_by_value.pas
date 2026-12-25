{ A nested routine: every call of one stands above its body. }
{$mode objfpc}{$H+}
type TM = procedure of object; TC = class procedure P; end;
procedure TC.P; begin WriteLn('P'); end;
var o: TC;
procedure Go; procedure Q(x: TM); begin x(); end; begin Q(@o.P); end;
begin o := TC.Create; Go; end.
