{ n.ToString in a function returning a class: crashed. }
{$mode delphi}
uses SysUtils;
type T = class end; function G(const path: Integer): T; begin Result := nil; WriteLn(path.ToString); end; function H(const path: Integer): TObject; begin Result := nil; WriteLn(path.ToString); end; begin G(1); H(2); end.
