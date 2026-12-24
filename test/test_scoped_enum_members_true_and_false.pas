{$mode objfpc}{$H+}{$SCOPEDENUMS ON}
type T = (False, True); U = (None, Some);
var t1: T; b: Boolean; const c = T.True;
begin t1 := T.True; WriteLn(Ord(t1), Ord(c)); b := True; if b and (t1 = T.True) then WriteLn('y'); case t1 of T.False: WriteLn('f'); T.True: WriteLn('t'); end; WriteLn(b); end.
