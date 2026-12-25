{ = class procedure P: the class opens a body. }
{$mode delphi}
type TL<T> = class FV: T; end;
  TD<K, V> = class procedure Z(const a: K; const b: V); procedure A2(const a: K; const b: V); end;
procedure TD<K, V>.A2(const a: K; const b: V); begin WriteLn(b <> nil); end;
procedure TD<K, V>.Z(const a: K; const b: V); begin end;
var d: TD<string, TL<Integer>>;
begin d := TD<string, TL<Integer>>.Create; d.A2('a', TL<Integer>.Create); end.
