{ with a value }
{$mode objfpc}{$H+}
type T1 = LongInt; T2 = Int64; generic TG<_T_> = class function N: string; end;
function TG.N: string; begin {$IF _T_=T1} Result := 'one'; {$ELSE} Result := 'other'; {$ENDIF} end;
type TA = specialize TG<T1>; TB = specialize TG<T2>; begin WriteLn(TA.Create.N, TB.Create.N); end.
