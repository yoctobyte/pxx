{ The same, two parameters of different types. }
{$mode delphi}
uses SysUtils;
type T = class end; function G(const path: string; n: Integer): T; begin Result := nil; WriteLn(n.ToString, path.Length); end; function H(const path: string; n: Integer): TObject; begin Result := nil; WriteLn(n.ToString, path.Length); end; begin G('a',1); H('b',2); end.
