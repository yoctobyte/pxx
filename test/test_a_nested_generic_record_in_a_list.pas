{ TList of a nested specialization, mode delphi }
{$mode delphi}
uses Generics.Collections;
type TNRec<T> = record V: T; N: Integer; end;
  TC = class
  type TNRec_S = TNRec<string>;
  var LS: TList<TNRec_S>; end;
var c: TC;
begin c := TC.Create; c.LS := nil; WriteLn('ok'); end.
