{ path.Length in a function returning a class. }
{$mode delphi}
uses SysUtils;
type T = class end; function G(const path: string): T; begin Result := nil; WriteLn(path.Length); end; function H(const path: string): TObject; begin Result := nil; WriteLn(path.Length); end; begin G('a'); H('bb'); end.
